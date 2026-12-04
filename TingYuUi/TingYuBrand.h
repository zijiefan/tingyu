//
//    Copyright (C) 2026
//
//    听雨 (TingYu) brand constants.
//
//    Only human-readable product strings live here. Process identifiers that
//    form a contract with the Go backend or with existing installations
//    (CLSID, pipe names, registry keys, %APPDATA%\Moqi, binary names) are
//    deliberately NOT renamed.
//

#pragma once

#include <string>

namespace TingYu {

inline constexpr wchar_t kProductName[] = L"听雨";
inline constexpr wchar_t kProductFullName[] = L"听雨输入法";
inline constexpr wchar_t kProductNameLatin[] = L"TingYu";
inline constexpr wchar_t kTagline[] = L"一帘疏雨，满纸清音";
inline constexpr wchar_t kCandidateUiDescription[] = L"听雨候选窗";

// The backend ships schema/profile names that still carry the old brand.
// Display surfaces run them through this so the product reads as 听雨 without
// requiring a coordinated backend release.
inline std::wstring rebrand(std::wstring text) {
    const struct { const wchar_t* from; const wchar_t* to; } kMap[] = {
        {L"墨奇输入法", kProductFullName},
        {L"墨奇", kProductName},
        {L"Moqi IM", L"TingYu IM"},
        {L"Moqi", kProductNameLatin},
    };
    for (const auto& rule : kMap) {
        const std::wstring from(rule.from);
        const std::wstring to(rule.to);
        size_t pos = 0;
        while ((pos = text.find(from, pos)) != std::wstring::npos) {
            text.replace(pos, from.size(), to);
            pos += to.size();
        }
    }
    return text;
}

} // namespace TingYu