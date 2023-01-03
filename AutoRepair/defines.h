#pragma once

#include <stdio.h>

//#define LOG_TRACE(fmt, ...) printf("[%s(%d)]" fmt "\n",__FUNCTION__, __LINE__, __VA_ARGS__)

#define LOG_TRACE(fmt, ...) printf("[%s](%d)" fmt "\n",__FUNCTION__, __LINE__, __VA_ARGS__)