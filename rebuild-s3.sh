#!/bin/sh

idf.py -B build-s3 fullclean

idf.py -B build-s3 -DIDF_TARGET=esp32s3 reconfigure

#idf.py -B build-s3 set-target esp32s3

rm sdkconfig

cp sdkconfig.s3 sdkconfig

idf.py -B build-s3 build
