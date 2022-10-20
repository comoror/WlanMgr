#pragma once
#include <Windows.h>
#include <atlstr.h>
#include <wlanapi.h>
#include <map>
#include <vector>
#include <string>
// https://blog.csdn.net/weixin_43956221/article/details/116171939
typedef struct WlanInfo
{
	CString cstrSSID;
	CString cstrPassword;
	GUID wlanGuid;
	bool bLinked;
	/// <summary>
	/// 信号，该成员的值介于0到100之间。值0表示实际RSSI信号强度为-100 dbm。值100表示实际RSSI信号强度为-50 dbm。
	/// 0   = -100
	/// 50  = -75
	/// 100 = -50
	/// </summary>
	int nSignalValue;
	bool isManualConnect = true;
	WlanInfo()
	{
		cstrSSID = "";
		cstrPassword = "";
		bLinked = false;
		nSignalValue = false;
		isManualConnect = true;
	}
	void WInfoClean()
	{
		cstrSSID = "";
		cstrPassword = "";
		bLinked = false;
		nSignalValue = true;
	}
}WINFO;

struct CPUTimeInfo
{
	FILETIME idleTime;
	FILETIME kernelTime;
	FILETIME userTime;
};
struct EventLogInfo
{
	std::string LogName;
	std::string LogTime;
	std::string LogID;
	std::string LogDescription;
	std::string LogGUID;
	std::string LogMode;
	std::string LogSSID;
	std::string LogReason;
	bool isUserDisconnect = false;
	void reset()
	{
		LogName = "";
		LogTime = "";
		LogID = "";
		LogDescription = "";
		LogGUID = "";
		LogMode = "";
		LogSSID = "";
		LogReason = "";
		isUserDisconnect = false;
	}
};

#define SMART_WIRELESS_REG_PATH L"SOFTWARE\\Lenovo\\SmartEngine\\Configs"
#define SMART_WIRELESS_REG_PATH_2 L"SOFTWARE\\Lenovo\\SmartEngine"
#define SMART_WIRELESS_REG_PROPERTY L"se_smartwireless"
#define SMART_SCENE_MODE_KEY L"scene_mode"
#define SMART_WIRELESS_REG_SUCCESS_COUNT L"sw_successcount"
#define SMART_WIRELESS_REG_CONNECT_TYPE L"sw_ctype"
#define ELOG_LINE "WEVTUTIL QE Microsoft-Windows-WLAN-AutoConfig/Operational /C:20 /RD:true /F:text"
class CWlanManager
{
#pragma region Instance
public:
	static CWlanManager& GetInstance()
	{
		static CWlanManager instance;
		return instance;
	}
private:
	CWlanManager();
	~CWlanManager();
#pragma endregion
public:
	bool SetAutoRepair(bool enable);// 20220412 更新wlan恢复代码
	/// <summary>
	/// 手动修复网络
	/// </summary>
	/// <returns></returns>
	bool ManualRepair();
	bool ManualRepairSilent();
	/// <summary>
	/// wifi恢复，判断类型连接上一次or所有网络循环
	/// </summary>
	/// <returns></returns>
	bool WlanRecovery();
	void GetConnectCount(DWORD& success)
	{
		success = successCount;
	}
	bool IsUserDisconnect();
	bool AddConnectCount();
	bool UpdateAvailableWlans();
	/// <summary>
	/// 判断是否用户断开，飞行模式，wlan开关打开，手动断开连接(断开后profile变化)
	/// </summary>
	/// <param name="isCheck"></param>
	/// <returns></returns>
	bool CheckIsUserDisconnect();
	/// <summary>
	/// 获取平均网速，平均网速需要乘以1024*8给限速使用
	/// </summary>
	DWORD GetWlanSpeed(bool isreset = false);
	bool GetSmartWirelessStatus(DWORD& status);
	bool SetSmartWirelessStatus(DWORD status);
	bool GetIsManualConnect();
	bool GetBestSignalAP(WINFO &bestInfo, WINFO& lastInfo,std::map<CString,int> &cancelList);
	bool ConnectWiFi(WINFO wInfo);
	bool HasInternetConnect();
private:
	HANDLE m_wlanHandle;
	WINFO lastWlan;
	/// <summary>
	/// 自动恢复网络开关0无功能，1关，2开
	/// </summary>
	DWORD smartStatus = 2;
	/// <summary>
	/// 记录可用连接
	/// </summary>
	std::map<CString, WINFO> canConnectWlans;
	/// <summary>
	/// 可用连接，根据信号排序
	/// </summary>
	std::vector<WINFO> list;
	DWORD successCount = 0;// 连接成功次数
	LONG global_speed = 0;
	EventLogInfo elog;
private:
	bool initialHandle();
	bool isManualConnect(WINFO wlanInfo);
	bool scanWiFi();
	/// <summary>
	/// 
	/// </summary>
	/// <returns></returns>
	bool getAvailableWlans();
	/// <summary>
	/// 
	/// </summary>
	/// <param name="wlanInfo"></param>
	/// <param name="signalIndex"></param>
	/// <returns></returns>
	bool getBestWlanInfo(WINFO& wlanInfo, int signalIndex);
	/// <summary>
	/// 指定SSID连接网络
	/// </summary>
	/// <param name="ssid"></param>
	/// <param name="key"></param>
	/// <returns></returns>
	bool connectWiFi(WINFO wInfo);
	bool getPasswordFromID(const GUID& wlanGuid, LPCWSTR wlanssid, CString& password);
	bool saveWlanConnectCount();
	bool isWlanConnected();
	bool registerCallback(bool isRegister);
};