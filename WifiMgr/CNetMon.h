#pragma once

#include <thread>
#include <map>
#include <condition_variable>

#include <Windows.h>
#include <atlbase.h>
#include <objbase.h>
#include <netlistmgr.h>

typedef VOID(WINAPI* NETCONN_CHANGE_CALLBACK) (GUID, DWORD);

class NetworkDetector : public INetworkConnectionEvents
{
public:
    NetworkDetector() :
        m_pNlm(nullptr),
        m_pSink(nullptr),
        m_pCpc(nullptr),
        m_pCp(nullptr),
        m_lRef(0),
        isRunning(false),
        isCoInitialized(false),
        m_dwCookie(0),
        m_listener_tid(0),
        funcCallback(nullptr)
    {};

    void Start(NETCONN_CHANGE_CALLBACK Callback);
    void Stop();

private:
    INetworkListManager* m_pNlm;
    CComPtr<IUnknown>                   m_pSink;
    CComPtr<IConnectionPointContainer>  m_pCpc;
    CComPtr<IConnectionPoint>           m_pCp;

    ULONG                               m_lRef;
    std::mutex                          m_lock;
    std::condition_variable             cv;
    bool                                isRunning = false;
    bool                                isCoInitialized = false;
    std::thread                         netDetectThread;
    DWORD                               m_listener_tid = 0;

    DWORD                               m_dwCookie;

    NETCONN_CHANGE_CALLBACK             funcCallback;

    void Run();
    void Reset();

public:
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) noexcept override;
    virtual ULONG   STDMETHODCALLTYPE AddRef(void) noexcept override;
    virtual ULONG   STDMETHODCALLTYPE Release(void) noexcept override;

    // Inherited via INetworkConnectionEvents
    virtual HRESULT STDMETHODCALLTYPE NetworkConnectionConnectivityChanged(GUID connectionId, NLM_CONNECTIVITY newConnectivity) override;
    virtual HRESULT STDMETHODCALLTYPE NetworkConnectionPropertyChanged(GUID connectionId, NLM_CONNECTION_PROPERTY_CHANGE flags) override;
};

class CNetMon
{
public:
    CNetMon() {}
    ~CNetMon() {}

    void RegisteCallback(NETCONN_CHANGE_CALLBACK pCallback);
    void UnRegisteCallback();

private:
    std::unique_ptr<NetworkDetector> networkDetector;
};