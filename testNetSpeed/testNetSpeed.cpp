// testNetSpeed.cpp : 此文件包含 "main" 函数。程序执行将在此处开始并结束。
//
#define _CRT_SECURE_NO_WARNINGS

#include <iostream>
#include <thread>

#include <Windows.h>
#include <wininet.h>
#include <atlstr.h>
#pragma comment(lib, "Urlmon.lib")
#pragma comment(lib, "wininet.lib")

#define URL_5M L"https://driverdl.lenovo.com.cn/lenovo/DriverFilesUploadFloder/42226/LenovoDM_Setup.exe"

using namespace std;

bool GetBandwidth(LONG& bw);

int main()
{
	long bandwidth = 0;
	GetBandwidth(bandwidth);

	SYSTEMTIME ct;
	GetLocalTime(&ct);

	char buf[100] = { 0 };
	sprintf(buf, "%02d-%02d %02d:%02d:%02d: %d\n", ct.wMonth, ct.wDay, ct.wHour, ct.wMinute, ct.wSecond, bandwidth);

	FILE* f = fopen("record.txt", "a+");
	fwrite(buf, 1, strlen(buf), f);
	fclose(f);
}

bool downloadFiles(LPCWSTR url, LPCWSTR downloadPath)
{
	// clean cache.
	DeleteUrlCacheEntry(url);
	// 
	if (URLDownloadToFile(NULL, url, downloadPath, 0, 0) == S_OK && PathFileExists(downloadPath))
	{
		return true;
	}
	else
	{
		return false;
	}
}


bool getBandwidth(LONG& bw, int index, int maxCount = 3)
{
	printf("download %d start\n", index);

	// get temppath
	TCHAR tszPath[MAX_PATH] = { 0 };
	GetTempPath(MAX_PATH, tszPath);
	CString tpath(tszPath);
	TCHAR buf[10] = { 0 };
	_stprintf(buf, _T("%d"), index);
	tpath.Append(buf, 10);
	// check wlan using
	// do one test;
	int max = maxCount;
	if (downloadFiles(URL_5M, tpath))
	{
	}
	double beginTime = GetTickCount64();
	while (max > 0)
	{
		max -= 1;
		downloadFiles(URL_5M, tpath);
		printf("download %d ok %d\n", index, max);
	}
	double endTime = GetTickCount64();
	HANDLE handle = CreateFile(tpath, FILE_READ_EA,
		FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
	if (handle != INVALID_HANDLE_VALUE)
	{
		LONG size = GetFileSize(handle, NULL);
		double time = (endTime - beginTime) / 1000;
		if (time != 0)
		{
			bw = (size * maxCount) / time;
		}
	}
	if (handle)
	{
		CloseHandle(handle);
	}
	if (PathFileExists(tpath))
	{
		DeleteFile(tpath);// 回收文件
	}
	return false;
}
bool GetBandwidth(LONG& bw)
{
	LONG global_speed1 = 0, global_speed2 = 0, global_speed3 = 0, global_speed4 = 0, global_speed5 = 0, global_speed6 = 0, global_speed7 = 0, global_speed8 = 0;
	bool end1 = false, end2 = false, end3 = false, end4 = false, end5 = false, end6 = false, end7 = false, end8 = false;
	auto sp1 = [&]
	{
		getBandwidth(global_speed1, 1);
		end1 = true;
		printf("speed11 = %d\n", global_speed1);
	};
	auto sp2 = [&]
	{
		getBandwidth(global_speed2, 2);
		end2 = true;
		printf("speed12 = %d\n", global_speed2);
	};
	auto sp3 = [&]
	{
		getBandwidth(global_speed3, 3);
		end3 = true;
		printf("speed13 = %d\n", global_speed3);
	};
	auto sp4 = [&]
	{
		getBandwidth(global_speed4, 4);
		end4 = true;
		printf("speed14 = %d\n", global_speed4);
	};
	auto sp5 = [&]
	{
		getBandwidth(global_speed5, 5);
		end5 = true;
		printf("speed15 = %d\n", global_speed5);
	};
	auto sp6 = [&]
	{
		getBandwidth(global_speed6, 6);
		end6 = true;
		printf("speed16 = %d\n", global_speed6);
	};
	auto sp7 = [&]
	{
		//getBandwidth(global_speed7, 7);
		end7 = true;
		printf("speed17 = %d\n", global_speed7);
	};
	auto sp8 = [&]
	{
		//getBandwidth(global_speed8, 8);
		end8 = true;
		printf("speed18 = %d\n", global_speed8);
	};
	thread t1(sp1);
	thread t2(sp2);
	thread t3(sp3);
	thread t4(sp4);
	thread t5(sp5);
	thread t6(sp6);
	thread t7(sp7);
	thread t8(sp8);
	t1.join();
	t2.join();
	t3.join();
	t4.join();
	t5.join();
	t6.join();
	t7.join();
	t8.join();

	bw = global_speed1 + global_speed2 + global_speed3 + global_speed4 + global_speed5 + global_speed6 + global_speed7 + global_speed8;
	return true;
}