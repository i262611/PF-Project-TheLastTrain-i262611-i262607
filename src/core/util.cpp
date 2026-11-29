#include "util.h"

#include <cstring>
#include <iostream>

int clampInt(int val, int minVal, int maxVal) {
    if (val < minVal) {
        return minVal;
    }
    if (val > maxVal) {
        return maxVal;
    }
    return val;
}

void trimWhitespace(char* str) {
    if (str == nullptr) {
        return;
    }

    char* start = str;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') {
        start++;
    }

    if (start != str) {
        char* dest = str;
        while (*start != '\0') {
            *dest = *start;
            dest++;
            start++;
        }
        *dest = '\0';
    }

    int len = static_cast<int>(std::strlen(str));
    while (len > 0) {
        char last = str[len - 1];
        if (last != ' ' && last != '\t' && last != '\r' && last != '\n') {
            break;
        }
        str[len - 1] = '\0';
        len--;
    }
}

bool stringEquals(const char* a, const char* b) {
    if (a == nullptr || b == nullptr) {
        return false;
    }
    return std::strcmp(a, b) == 0;
}

void printHeader(const char* title) {
    std::cout << "-------------------------------------------\n";
    if (title != nullptr) {
        std::cout << " " << title << "\n";
    }
    std::cout << "-------------------------------------------\n";
}

void clearScreen() {
    std::cout << "\n\n";
}
