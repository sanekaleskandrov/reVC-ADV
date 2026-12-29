#pragma once
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <new>
#include <cstdlib>
extern "C" int vc_format(char*,size_t,const char*,...);
void* cacheAlloc(size_t);
void* bootGraphPage(unsigned);
void traceVC(int);
bool saveRecord(int,const void*,const void*,bool);
int systemLocale();
#define snprintf vc_format
#define printf(...) ((void)0)
#define malloc(n) cacheAlloc(n)
#define calloc(count,n) cacheAlloc((count)*(n))
#define free(p) ((void)0)
