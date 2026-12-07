/*
 * Created by v1tr10l7 on 05.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <pthread.h>
#define PTHREAD_PRIO_PROTECT 2

extern "C" 
{
    inline int pthread_mutexattr_setprioceiling(pthread_mutexattr_t *attr, int prioceiling)
    {
        return 0;
    }
    inline int pthread_cancel(pthread_t)
    {
        return 0;
    }
#if __ANDROID_API__ < 28
    inline int pthread_mutexattr_setprotocol(pthread_mutexattr_t*, int)
    {
        return 0;
    }
#endif
}; // extern "C"
