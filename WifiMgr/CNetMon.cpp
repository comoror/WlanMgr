#include "pch.h"
#include "CNetMon.h"

#define NETDETECTOR_STOP            WM_USER+1
#define NETDETECTOR_COM_SETTLE_MS   1000

HRESULT NetworkDetector::QueryInterface(REFIID riid, void** ppv) noexcept
{
    static const QITAB rgqit[] =
    {
        QITABENT(NetworkDetector, INetworkConnectionEvents),
        { nullptr,0 }
    };
    return QISearch(this, rgqit, riid, ppv);
}

ULONG NetworkDetector::AddRef(void) noexcept
{
    return InterlockedIncrement((LONG*)&m_lRef);
}

ULONG NetworkDetector::Release(void) noexcept
{
    ULONG ulNewRef = (ULONG)InterlockedDecrement((LONG*)&m_lRef);
    if (ulNewRef == 0)
    {
        DBG_INFO("NetworkDetector last instance released (this=%p)", this);
    }
    return ulNewRef;
}

HRESULT NetworkDetector::NetworkConnectionConnectivityChanged(GUID connectionId, NLM_CONNECTIVITY newConnectivity)
{
    DBG_INFO("NetworkConnectionConnectivityChanged: %hs, 0x%08X", util_string::guid_to_string(connectionId).c_str(), newConnectivity);

    auto updateConnStatusThread = std::thread([=]()
        {
            std::unique_lock<std::mutex> lock(m_lock);
            if (funcCallback != nullptr)
            {
                funcCallback(connectionId, newConnectivity);
            }

            if ((newConnectivity == 0) || (newConnectivity & 0xFFF0))
            {
                //CWlanManager::GetInstance().detectWifiConnected();
            }
        });
    updateConnStatusThread.detach();

    return RPC_S_OK;
}

HRESULT NetworkDetector::NetworkConnectionPropertyChanged(GUID connectionId, NLM_CONNECTION_PROPERTY_CHANGE flags)
{
    UNREFERENCED_PARAMETER(connectionId);
    UNREFERENCED_PARAMETER(flags);

    return RPC_S_OK;
}

void NetworkDetector::Run()
{
    __try
    {
        HRESULT hr = CoInitialize(nullptr);
        if (FAILED(hr))
        {
            DBG_ERROR("CoInitialize Failed: 0x%08X", hr);
            __leave;
        }

        isCoInitialized = true;

        hr = CoCreateInstance(
            CLSID_NetworkListManager,
            nullptr,
            CLSCTX_ALL,
            IID_INetworkListManager,
            (void**)&m_pNlm);
        if (FAILED(hr))
        {
            DBG_ERROR("Unable to CoCreateInstance for CLSID_NetworkListManager: 0x%08X", hr);
            return;
        }

        DBG_INFO("start listening to events...");
        hr = m_pNlm->QueryInterface(IID_IUnknown, (void**)&m_pSink);
        if (FAILED(hr))
        {
            DBG_ERROR("cannot query IID_IUnknown: 0x%08X", hr);
            __leave;
        }

        m_pSink = (INetworkConnectionEvents*)this;

        hr = m_pNlm->QueryInterface(IID_IConnectionPointContainer, (void**)&m_pCpc);
        if (FAILED(hr))
        {
            DBG_ERROR("Unable to QueryInterface IID_IConnectionPointContainer: 0x%08X", hr);
            __leave;
        }

        hr = m_pCpc->FindConnectionPoint(IID_INetworkConnectionEvents, &m_pCp);
        if (FAILED(hr))
        {
            DBG_ERROR("Unable to FindConnectionPoint : 0x%08X", hr);
            __leave;
        }

        hr = m_pCp->Advise(m_pSink, &m_dwCookie);
        if (FAILED(hr))
        {
            DBG_ERROR("Unable to Advise : 0x%08X", hr);
            __leave;
        }

        DBG_INFO("listening to INetworkConnectionEvents... OK");

        cv.notify_all();

        MSG msg;
        while (GetMessage(&msg, NULL, 0, 0) > 0)
        {
            switch (msg.message)
            {
            case NETDETECTOR_STOP:
                PostQuitMessage(0);
                break;
            default:
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        DBG_ERROR("Handled exception in network detection");
    }
}

void NetworkDetector::Reset()
{
    if (m_pCp != nullptr)
    {
        m_pCp->Unadvise(m_dwCookie);
        m_pCp = nullptr;
    }

    if (m_pSink)
    {
        m_pSink.Release();
        m_pSink = NULL;
    }
    if (m_pCpc)
    {
        m_pCpc.Release();
        m_pCpc = NULL;
    }

    if (m_pNlm != nullptr)
    {
        m_pNlm->Release();
        m_pNlm = nullptr;
    };

    if (isCoInitialized)
    {
        CoUninitialize();
        isCoInitialized = false;
    }
}

void NetworkDetector::Start(NETCONN_CHANGE_CALLBACK Callback)
{
    funcCallback = Callback;

    // Start a new thread. Notify waiters on exit.
    netDetectThread = std::thread([this]()
        {
            isRunning = true;
            m_listener_tid = GetCurrentThreadId();
            Run();
            Reset();
            DBG_INFO("NetworkDetector tid=%u is shutting down..", m_listener_tid);
            m_listener_tid = 0;
            isRunning = false;
            cv.notify_all();
        });

    if (netDetectThread.joinable())
    {
        DBG_INFO("NetworkDetector is starting...");
        {
            std::unique_lock<std::mutex> lock(m_lock);
            // Wait for up to NETDETECTOR_COM_SETTLE_MS ms until:
            // - COM object is ready; OR
            // - COM object can't be started (pre-Win 8 scenario)
            int retry = 1;
            constexpr int max_retries = 2;
            while (isRunning && cv.wait_for(lock, std::chrono::milliseconds(NETDETECTOR_COM_SETTLE_MS))
                == std::cv_status::timeout && (retry < max_retries))
            {
                DBG_INFO("NetworkDetector starting up... [%u]", retry);
                retry++;
            }
            DBG_INFO("NetworkDetector tid=%u running=%u", m_listener_tid, isRunning);
        }
    }
    else
    {
        std::lock_guard<std::mutex> lk(m_lock);
        DBG_ERROR("NetworkDetector thread can't be started!");
        isRunning = false;
    }
}

void NetworkDetector::Stop()
{
    if (netDetectThread.joinable())
    {
        std::unique_lock<std::mutex> lk(m_lock);
        try {
            if (!isRunning || m_listener_tid == 0 ||
                !PostThreadMessage(m_listener_tid, NETDETECTOR_STOP, 0, NULL))
            {
                // Without detaching, we risk throwing an exception in the destructor.
                // There is a chance that our code has finished, but the thread
                // hasn't fully terminated, or the thread has already exited and
                // isRunning is false. Alternatively, we may have never gotten
                // a thread_id.
                netDetectThread.detach();
                DBG_ERROR("NetworkDetector thread unable to be shut down.");
            }
            else
            {
                lk.unlock();
                netDetectThread.join();
                DBG_INFO("NetworkDetector tid=%u has stopped.", m_listener_tid);
            }
        }
        catch (std::system_error& ex)
        {
            UNREFERENCED_PARAMETER(ex);
            DBG_ERROR("NetworkDetector tid=%u is already stopped.", m_listener_tid);
        }
    }
}

void CNetMon::RegisteCallback(NETCONN_CHANGE_CALLBACK Callback)
{
    networkDetector = std::unique_ptr<NetworkDetector>(new NetworkDetector());
    networkDetector->AddRef();
    networkDetector->Start(Callback);
}

void CNetMon::UnRegisteCallback()
{
    networkDetector->Stop();
    networkDetector->Release();
}
