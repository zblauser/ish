#!/bin/sh
gcc -msse2 movmskps.c -o movmskps
./movmskps
