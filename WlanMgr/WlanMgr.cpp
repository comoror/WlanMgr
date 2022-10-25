// WlanMgr.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include "CWlanManager.h"

int main()
{
    CWlanManager::GetInstance().SetAutoRepair(true);

    std::cout << "Hello World!\n";
}
