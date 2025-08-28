#pragma once
#include <string>
#include <cstring> 

inline void trim(std::string &s) {
    // remove trailing and leading whitespace
    const char* ws = " \n\r\t";
    while (!s.empty() && strchr(ws, s.back())) s.pop_back();
    size_t i = 0;
    while (i < s.size() && strchr(ws, s[i])) ++i;
    if (i > 0) s.erase(0, i);
}