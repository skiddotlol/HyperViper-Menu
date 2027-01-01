#pragma once
enum { ANDROID_LOG_INFO, ANDROID_LOG_ERROR };
extern "C" int __android_log_print(int, char const*, char const*, ...);
