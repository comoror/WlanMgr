#pragma once
namespace WlanNotify
{
	void OnNotificationCallback(PVOID pNotifyData, PVOID pContext);
	DWORD RegisteCallback(bool isRegister, PVOID pContext);
};

