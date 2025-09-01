#!/bin/sh

idf.py -B build-cam fullclean

idf.py -B build-cam -DIDF_TARGET=esp32s3 reconfigure

#idf.py -B build-cam set-target esp32s3

rm sdkconfig

cp sdkconfig.cam sdkconfig

idf.py -B build-cam build
