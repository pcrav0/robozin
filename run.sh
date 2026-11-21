#!/bin/sh
idf.py flash monitor --disable-auto-color | sed -r "s/\x1B\[([0-9]{1,3}(;[0-9]{1,2};?)?)?[mGK]//g"
