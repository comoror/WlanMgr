#include <Windows.h>
#include "CNetMon.h"

#define NETDETECTOR_STOP            WM_USER+1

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
        printf("NetworkDetector last instance released (this=%p)", this);
    }
    return ulNewRef;
}

HRESULT NetworkDetector::NetworkConnectionConnectivityChanged(GUID connectionId, NLM_CONNECTIVITY newConnectivity)
{
    auto updateConnStatusThread = std::thread([=]()
        {
            std::unique_lock<std::mutex> lock(m_lock);
            if (m_funcCallback != nullptr)
            {
                m_funcCallback(connectionId, newConnectivity);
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
            printf("CoInitialize Failed: 0x%08X", hr);
            __leave;
        }

        m_bIsCoInitialized = true;

        hr = CoCreateInstance(
            CLSID_NetworkListManager,
            nullptr,
            CLSCTX_ALL,
            IID_INetworkListManager,
            (void**)&m_pNlm);
        if (FAILED(hr))
        {
            printf("Unable to CoCreateInstance for CLSID_NetworkListManager: 0x%08X", hr);
            return;
        }

        printf("start listening to events...");
        hr = m_pNlm->QueryInterface(IID_IUnknown, (void**)&m_pSink);
        if (FAILED(hr))
        {
            printf("cannot query IID_IUnknown: 0x%08X", hr);
            __leave;
        }

        m_pSink = (INetworkConnectionEvents*)this;

        hr = m_pNlm->QueryInterface(IID_IConnectionPointContainer, (void**)&m_pCpc);
        if (FAILED(hr))
        {
            printf("Unable to QueryInterface IID_IConnectionPointContainer: 0x%08X", hr);
            __leave;
        }

        hr = m_pCpc->FindConnectionPoint(IID_INetworkConnectionEvents, &m_pCp);
        if (FAILED(hr))
        {
            printf("Unable to FindConnectionPoint : 0x%08X", hr);
            __leave;
        }

        hr = m_pCp->Advise(m_pSink, &m_dwCookie);
        if (FAILED(hr))
        {
            printf("Unable to Advise : 0x%08X", hr);
            __leave;
        }

        printf("listening to INetworkConnectionEvents... OK");

        m_bIsRunning = true;

        //can't use WaitForSingleObject();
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
        printf("Handled exception in network detection");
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

    if (m_bIsCoInitialized)
    {
        CoUninitialize();
        m_bIsCoInitialized = false;
    }
}

void NetworkDetector::Start(NETCONN_CHANGE_CALLBACK Callback)
{
    m_funcCallback = Callback;

    //ASSERT(m_bIsRunning == false);

    // Start a new thread. Notify waiters on exit.
    m_threadNetDetect = std::thread([this]()
        {
            m_tidListener = GetCurrentThreadId();
            Run();
            Reset();
            printf("NetworkDetector tid=%u is shutting down..", m_tidListener);
            m_tidListener = 0;
            m_bIsRunning = false;
        });

    if (m_threadNetDetect.joinable())
    {
        printf("NetworkDetector is starting...");
        int retry = 1;
        while (!m_bIsRunning)
        {
            printf("NetworkDetector starting up... [%u]", retry++);
            Sleep(10);
        }
        printf("NetworkDetector tid=%u", m_tidListener);
    }
    else
    {
        printf("NetworkDetector thread can't be started!");
        m_bIsRunning = false;
    }
}

void NetworkDetector::Stop()
{
    if (m_threadNetDetect.joinable())
    {
        try {
            if (!m_bIsRunning || m_tidListener == 0 ||
                !PostThreadMessage(m_tidListener, NETDETECTOR_STOP, 0, NULL))
            {
                // Without detaching, we risk throwing an exception in the destructor.
                // There is a chance that our code has finished, but the thread
                // hasn't fully terminated, or the thread has already exited and
                // m_bIsRunning is false. Alternatively, we may have never gotten
                // a thread_id.
                m_threadNetDetect.detach();
                printf("NetworkDetector thread unable to be shut down.");
            }
            else
            {
                m_threadNetDetect.join();
                printf("NetworkDetector tid=%u has stopped.", m_tidListener);
            }
        }
        catch (std::system_error& ex)
        {
            UNREFERENCED_PARAMETER(ex);
            printf("NetworkDetector tid=%u is already stopped.", m_tidListener);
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
