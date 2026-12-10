#pragma once
#include "windows.h"
#define SDDL_REVISION_1 1
inline int ConvertStringSecurityDescriptorToSecurityDescriptorA(const char*, DWORD, PSECURITY_DESCRIPTOR* p, DWORD*) {
    *p = nullptr;
    return 1;
}
