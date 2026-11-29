/*
 * Light Kick TV for PS5 - where the app's files are. On the console the app's
 * own folder is /app0 (read only) and storage is /data. PC builds run in a
 * work folder with their own app0/ and data/ next to them, so the same paths
 * work everywhere. SPDX-License-Identifier: MIT
 */

#pragma once

#if defined(STARTER_PREVIEW) || defined(LKT_PC)
#define LKT_APP0 "app0"
#define LKT_SYSTEM "data"
#else
#define LKT_APP0 "/app0"
#define LKT_SYSTEM "/data"
#endif

// The app's own folder in the console's storage: follows, resume points, settings.
#define LKT_DATA LKT_SYSTEM "/light-kick-tv"
#define LKT_STORE LKT_DATA "/store.txt"
#define LKT_CACHE LKT_DATA "/cache"

#define LKT_FONTS LKT_APP0 "/assets/fonts/"
#define LKT_ICON LKT_APP0 "/sce_sys/icon0.png"
