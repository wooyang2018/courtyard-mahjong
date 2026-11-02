#pragma once
#include "CoreMinimal.h"
#include <string>

// Shared display conversions; no rule or strategy decisions belong here.
inline FString ToDisplayText(const std::string& Value){return UTF8_TO_TCHAR(Value.c_str());}
inline FString PlayerLabel(int Seat){
    return Seat==0?TEXT("你"):Seat==1?TEXT("左席 · 竹影"):TEXT("右席 · 松风");
}
