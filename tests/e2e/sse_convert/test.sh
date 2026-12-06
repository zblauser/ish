#!/bin/sh
gcc -msse2 sse_convert.c -o sse_convert
./sse_convert
