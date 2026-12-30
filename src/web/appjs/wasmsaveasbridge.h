/*
 * SPDX-License-Identifier: GPL-3.0-only
 * Local patch (web/android): tiny bridge for the Save As flow between the
 * WebApi layer and ProjectActionsController (single pending file name).
 */
#pragma once

#include <cctype>
#include <cstring>
#include <string>
#include <vector>

#include <QString>

#include "io/path.h"

#ifdef Q_OS_WASM
#include <emscripten/val.h>
#endif

namespace mscore_bridge {

inline std::string& pendingSaveAsName()
{
    static std::string s_name;
    return s_name;
}

#ifdef Q_OS_WASM
inline void callJsRequestSaveAsName()
{
    emscripten::val::global("__mscoreRequestSaveAsName")();
}
#endif

// Local patch (web/android): base name of a score's save file (no directory,
// no known score suffix, path-hostile characters replaced).
inline std::string wasmScoreBaseName(const QString& displayName)
{
    std::string base = displayName.toStdString();
    const size_t slash = base.find_last_of("/\\");
    if (slash != std::string::npos) {
        base = base.substr(slash + 1);
    }
    static const char* exts[] = { ".mscz", ".mscx", ".mxl", ".musicxml", ".xml", ".mid", ".midi", ".kar" };
    for (const char* ext : exts) {
        const size_t el = std::strlen(ext);
        if (base.size() > el) {
            std::string tail = base.substr(base.size() - el);
            for (char& c : tail) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            if (tail == ext) {
                base.resize(base.size() - el);
                break;
            }
        }
    }
    for (char& c : base) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            c = '_';
        }
    }
    if (base.empty() || base == "." || base == "..") {
        base = "Untitled";
    }
    return base;
}

// Local patch (web/android): multi-score tabs - save target for a score tab.
// The wasm build saves every score to /mu/temp/<name>.mscz and the shell
// writes it to Downloads/MuseScore/<name>.mscz. When another open tab already
// uses the same name (e.g. two new scores both called "未命名乐谱"), a " (2)",
// " (3)" ... suffix keeps the saved files and the tab titles apart, so saving
// one tab never overwrites another tab's file.
inline muse::io::path_t wasmScoreSavePath(const QString& displayName, const std::vector<QString>& otherOpenDisplayNames)
{
    std::string base = wasmScoreBaseName(displayName);
    std::vector<std::string> used;
    for (const QString& name : otherOpenDisplayNames) {
        used.push_back(wasmScoreBaseName(name));
    }
    auto isUsed = [&used](const std::string& candidate) {
        for (const std::string& u : used) {
            if (u == candidate) {
                return true;
            }
        }
        return false;
    };
    if (isUsed(base)) {
        for (int i = 2; i < 1000; ++i) {
            std::string candidate = base + " (" + std::to_string(i) + ")";
            if (!isUsed(candidate)) {
                base = candidate;
                break;
            }
        }
    }
    return muse::io::path_t("/mu/temp/" + base + ".mscz");
}

// Sanitized /mu/temp/<name>.mscz for the Save As flow (shared by WebApi and
// ProjectActionsController).
inline muse::io::path_t buildWasmSaveAsPath(std::string rawName, const QString& fallbackName)
{
    auto trim = [](std::string s) {
        size_t b = s.find_first_not_of(" \t\r\n");
        size_t e = s.find_last_not_of(" \t\r\n");
        return (b == std::string::npos) ? std::string() : s.substr(b, e - b + 1);
    };
    rawName = trim(rawName);
    static const char* exts[] = { ".mscz", ".mscx", ".mxl", ".musicxml", ".xml", ".mid", ".midi", ".kar" };
    for (const char* ext : exts) {
        const size_t el = std::strlen(ext);
        if (rawName.size() > el) {
            std::string tail = rawName.substr(rawName.size() - el);
            for (char& c : tail) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            if (tail == ext) {
                rawName.resize(rawName.size() - el);
                break;
            }
        }
    }
    for (char& c : rawName) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            c = '_';
        }
    }
    if (rawName.empty()) {
        std::string fb = fallbackName.toStdString();
        const size_t slash = fb.find_last_of("/\\");
        if (slash != std::string::npos) {
            fb = fb.substr(slash + 1);
        }
        rawName = trim(fb);
        if (rawName.empty() || rawName == "." || rawName == "..") {
            rawName = "Untitled";
        }
    }
    return muse::io::path_t("/mu/temp/" + rawName + ".mscz");
}

} // namespace mscore_bridge
