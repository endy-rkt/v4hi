#!/bin/bash
# variant.sh "<params>" out.cpp
sed "s|static const char\* PARAMS = \".*\";|static const char* PARAMS = \"$1\";|" bot.cpp > "$2"
