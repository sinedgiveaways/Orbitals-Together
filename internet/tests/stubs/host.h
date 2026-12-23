#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdio.h>
typedef struct {uint64_t x[8];} Cpu;
static inline uint64_t arg_x(const Cpu*c,int i){return c->x[i];}
static inline void*arg_p(const Cpu*c,int i){return(void*)(uintptr_t)c->x[i];}
static inline void ret_x(Cpu*c,uint64_t v){c->x[0]=v;}
static inline void mem_commit_range(uint64_t a,uint64_t n){(void)a;(void)n;}
static inline void*mem_kernel_alloc(size_t n,size_t a){(void)a;return calloc(1,n);}
static inline int kern_core_away(void){return 0;}
static inline void kern_core_back(int*x){(void)x;}
static inline void rt_log(const char *fmt,...){va_list a;va_start(a,fmt);vfprintf(stderr,fmt,a);fputc('\n',stderr);va_end(a);}
#define HOST_OVERRIDE(sym,func)
