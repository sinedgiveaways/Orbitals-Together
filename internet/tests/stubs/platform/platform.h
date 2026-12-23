#pragma once
#include <pthread.h>
#include <unistd.h>
#include <stdint.h>
#include <stdlib.h>
typedef pthread_mutex_t PlatMutex;
#define PLAT_MUTEX_INIT PTHREAD_MUTEX_INITIALIZER
static inline void plat_mutex_lock(PlatMutex*m){pthread_mutex_lock(m);}
static inline void plat_mutex_unlock(PlatMutex*m){pthread_mutex_unlock(m);}
static inline int32_t plat_inc32(volatile int32_t*x){return __atomic_add_fetch(x,1,__ATOMIC_SEQ_CST);}
static inline void plat_sleep_ms(uint32_t n){usleep((useconds_t)n*1000);}
static inline int plat_setenv(const char*n,const char*v){return (v?setenv(n,v,1):unsetenv(n))==0;}
