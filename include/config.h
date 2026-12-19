#pragma once

// Copy these four definitions into include/local.h for a private build.
#if __has_include("local.h")
#include "local.h"
#else
#define WEATHER_CITY "HELSINGFORS"
#define WEATHER_LATITUDE "60.17"
#define WEATHER_LONGITUDE "24.94"
#define DEFAULT_SERVER "calendar.local:3001"
#endif
