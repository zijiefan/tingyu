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

#include <cwctype>
#include <string>

namespace TingYu {

inline constexpr wchar_t kProductName[] = L"听雨";
inline constexpr wchar_t kProductFullName[] = L"听雨输入法";
inline constexpr wchar_t kProductNameLatin[] = L"TingYu";
inline constexpr wchar_t kTagline[] = L"一帘疏雨，满纸清音";
inline constexpr wchar_t kCandidateUiDescription[] = L"听雨候选窗";

// The backend ships schema/profile names that still carry the old brand
// ("中州韵 (MOQI)", "墨奇输入法…"). Display surfaces run them through this so
// the product reads as 听雨 without requiring a coordinated backend release.
inline std::wstring replaceInsensitive(std::wstring text, const std::wstring& from,
                                       const std::wstring& to) {
    const auto lowered = [](std::wstring s) {
        for (auto& ch : s) {
            ch = static_cast<wchar_t>(::towlower(ch));
        }
        return s;
    };
    std::wstring lower = lowered(text);
    const std::wstring fromLower = lowered(from);
    const std::wstring toLower = lowered(to);
    size_t pos = 0;
    while ((pos = lower.find(fromLower, pos)) != std::wstring::npos) {
        text.replace(pos, from.size(), to);
        lower.replace(pos, from.size(), toLower);
        pos += to.size();
    }
    return text;
}

inline std::wstring rebrand(std::wstring text) {
    text = replaceInsensitive(text, L"墨奇输入法", kProductFullName);
    text = replaceInsensitive(text, L"墨奇", kProductName);
    text = replaceInsensitive(text, L"moqi", kProductName);
    text = replaceInsensitive(text, L"中州韵", kProductName);
    // "中州韵 (MOQI)" becomes "听雨 (听雨)"; collapse the redundant tail.
    text = replaceInsensitive(text, L"听雨 (听雨)", kProductName);
    text = replaceInsensitive(text, L"听雨（听雨）", kProductName);
    text = replaceInsensitive(text, L" ()", L"");
    text = replaceInsensitive(text, L"（）", L"");
    return text;
}

} // namespace TingYu