#!/bin/sh
gcc -msse2 sse_packed_math.c -o sse_packed_math
./sse_packed_math
