#pragma once
#ifdef HV_STEAM
int hvLog(int bad, char const* format, ...) __attribute__((format(gnu_printf, 2, 3)));
#define LOGI(...) hvLog(0, __VA_ARGS__)
#define LOGE(...) hvLog(1, __VA_ARGS__)
#else
#include <android/log.h>
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "HyperViper", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "HyperViper", __VA_ARGS__)
#endif
