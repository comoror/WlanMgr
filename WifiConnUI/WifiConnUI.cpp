// WifiConnUI.cpp : 此文件包含 "main" 函数。程序执行将在此处开始并结束。
//

#ifndef UNICODE
#define UNICODE
#endif

#include <windows.h>
#include <shellapi.h>

// Need to link with shell32.lib
#pragma comment(lib, "shell32.lib")

void wmain()
{
    ShellExecute(
        NULL,
        L"open",
        L"shell:::{21EC2020-3AEA-1069-A2DD-08002B30309D}\\::{38a98528-6cbf-4ca9-8dc0-b1e1d10f7b1b}",
        NULL,
        NULL,
        SW_SHOWNORMAL);
}