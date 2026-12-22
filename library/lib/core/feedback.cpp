// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/feedback.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <vector>

namespace aurore
{

const char* toString(Haptic haptic)
{
    switch (haptic)
    {
        case Haptic::TOGGLE_ON:
            return "toggle on";
        case Haptic::TOGGLE_OFF:
            return "toggle off";
        case Haptic::SELECTION:
            return "selection";
        case Haptic::LIMIT:
            return "limit";
        case Haptic::LONG_PRESS:
            return "long press";
        case Haptic::CONFIRM:
            return "confirm";
        case Haptic::REJECT:
            return "reject";
    }
    return "unknown";
}

const char* toString(PointerShape shape)
{
    switch (shape)
    {
        case PointerShape::ARROW:
            return "arrow";
        case PointerShape::HAND:
            return "hand";
        case PointerShape::IBEAM:
            return "ibeam";
    }
    return "unknown";
}

std::optional<PointerStyle> parsePointerStyle(std::string_view text)
{
    if (text == "system")
        return PointerStyle::SYSTEM;
    if (text == "hand")
        return PointerStyle::HAND;
    return std::nullopt;
}

float CaretBlink::alphaAt(int64_t elapsed) const
{
    if (!this->movesAfter(elapsed) || elapsed < 0)
        return 1.0f;
    const int64_t cycle = ((int64_t)this->on + this->off) * 1000;
    const int64_t at    = elapsed % cycle;
    if (!this->fade)
        return at < (int64_t)this->on * 1000 ? 1.0f : 0.0f;
    // GTK's compute_blink (gtktext.c)
    const float phase = (float)at / (float)cycle;
    if (phase < 0.25f)
        return 1.0f;
    if (phase < 0.5f)
        return 1.0f - 4.0f * (phase - 0.25f);
    if (phase < 0.75f)
        return 0.0f;
    return 4.0f * (phase - 0.75f);
}

bool CaretBlink::movesAfter(int64_t elapsed) const
{
    return this->on > 0 && this->off > 0 && (this->timeout <= 0 || elapsed < (int64_t)this->timeout * 1000);
}

namespace
{
    std::optional<int> wholeNumber(std::string_view text)
    {
        int value         = 0;
        auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (text.empty() || error != std::errc() || end != text.data() + text.size())
            return std::nullopt;
        return value;
    }

    constexpr int LONGEST_CYCLE = 60000; // ms: beyond, the setting is not one

    SystemCaret caretOfCycle(int cycle)
    {
        SystemCaret caret;
        caret.blinks = true;
        caret.on     = cycle - cycle / 2;
        caret.off    = cycle / 2;
        return caret;
    }
} // namespace

std::optional<CaretBlink> parseCaretBlink(std::string_view text)
{
    std::vector<std::string_view> words;
    for (size_t pos = 0; pos < text.size();)
    {
        const size_t start = text.find_first_not_of(" \t", pos);
        if (start == std::string_view::npos)
            break;
        const size_t end = std::min(text.find_first_of(" \t", start), text.size());
        words.push_back(text.substr(start, end - start));
        pos = end;
    }

    CaretBlink blink;
    if (words.size() == 1 && words[0] == "steady")
    {
        blink.off = 0;
        return blink;
    }
    if (words.empty())
        return std::nullopt;
    const std::optional<int> cycle = wholeNumber(words[0]);
    if (!cycle || *cycle < 2 || *cycle > LONGEST_CYCLE)
        return std::nullopt;
    blink.on    = *cycle - *cycle / 2;
    blink.off   = *cycle / 2;
    size_t next = 1;
    if (next < words.size() && words[next] == "fade")
    {
        blink.fade = true;
        next++;
    }
    if (next < words.size())
    {
        const std::optional<int> timeout = wholeNumber(words[next++]);
        if (!timeout || *timeout <= 0)
            return std::nullopt;
        blink.timeout = *timeout;
    }
    if (next != words.size())
        return std::nullopt;
    return blink;
}

CaretBlink caretWithSystem(CaretBlink blink, const SystemCaret& system)
{
    if (system.on)
        blink.on = *system.on;
    if (system.off)
        blink.off = *system.off;
    if (system.timeout)
        blink.timeout = *system.timeout;
    if (system.blinks && !*system.blinks)
        blink.off = 0;
    return blink;
}

std::optional<SystemCaret> caretFromWindows(uint32_t blinkTime)
{
    if (blinkTime == 0xFFFFFFFFu)
    {
        SystemCaret steady;
        steady.blinks = false;
        return steady;
    }
    if (blinkTime == 0 || blinkTime > (uint32_t)LONGEST_CYCLE / 2)
        return std::nullopt;
    return caretOfCycle((int)blinkTime * 2);
}

std::optional<SystemCaret> caretFromMac(std::optional<double> on, std::optional<double> off)
{
    auto usable = [](const std::optional<double>& ms)
    { return ms && std::isfinite(*ms) && *ms >= 1.0 && *ms <= LONGEST_CYCLE; };
    SystemCaret caret;
    if (usable(on))
        caret.on = (int)std::lround(*on);
    if (usable(off))
        caret.off = (int)std::lround(*off);
    if (!caret.on && !caret.off)
        return std::nullopt;
    caret.blinks = true;
    return caret;
}

std::optional<SystemCaret> caretFromGnome(std::optional<bool> blink, std::optional<int> time, std::optional<int> timeout)
{
    if (!blink && !time && !timeout)
        return std::nullopt;
    SystemCaret caret;
    if (time && *time >= 100 && *time <= 2500) // the range of the schema
        caret = caretOfCycle(*time);
    if (blink)
        caret.blinks = *blink;
    // From a day on, "never stops"
    if (timeout && *timeout > 0)
        caret.timeout = *timeout < 86400 ? *timeout * 1000 : 0;
    return caret;
}

std::optional<SystemCaret> caretFromKdeglobals(std::string_view text)
{
    bool inKde = false;
    for (size_t pos = 0; pos < text.size();)
    {
        const size_t eol      = std::min(text.find('\n', pos), text.size());
        std::string_view line = text.substr(pos, eol - pos);
        pos                   = eol + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            line.remove_suffix(1);
        if (line.starts_with('['))
        {
            inKde = line == "[KDE]";
            continue;
        }
        constexpr std::string_view KEY = "CursorBlinkRate=";
        if (!inKde || !line.starts_with(KEY))
            continue;
        const std::optional<int> rate = wholeNumber(line.substr(KEY.size()));
        if (!rate)
            return std::nullopt;
        if (*rate > 0)
            return caretOfCycle(std::clamp(*rate, 200, 2000));
        SystemCaret steady;
        steady.blinks = false;
        return steady;
    }
    return std::nullopt;
}

SystemSound systemSoundFor(std::string_view profile, Sound sound)
{
    const bool android = profile == "android";
    const bool desktop = profile == "windows" || profile == "macos" || profile == "gnome" || profile == "kde";
    switch (sound)
    {
        case SOUND_FOCUS_ERROR:
        case SOUND_CLICK_ERROR:
            return desktop ? SystemSound::ALERT : SystemSound::NONE;
        case SOUND_CLICK:
        case SOUND_CLICK_SIDEBAR:
            return android ? SystemSound::CLICK : SystemSound::NONE;
        case SOUND_FOCUS_CHANGE:
        case SOUND_FOCUS_SIDEBAR:
            return android ? SystemSound::NAVIGATION : SystemSound::NONE;
        default:
            return SystemSound::NONE;
    }
}

SystemSoundPlayer::SystemSoundPlayer(std::string profile, std::function<bool(SystemSound)> emit, std::function<int64_t()> clock)
    : profile(std::move(profile))
    , emit(std::move(emit))
    , clock(std::move(clock))
{
}

bool SystemSoundPlayer::load(enum Sound sound)
{
    return systemSoundFor(this->profile, sound) != SystemSound::NONE;
}

bool SystemSoundPlayer::play(enum Sound sound, float)
{
    const SystemSound wanted = systemSoundFor(this->profile, sound);
    if (wanted == SystemSound::NONE)
        return false;
    if (wanted == SystemSound::ALERT)
    {
        const int64_t now   = this->clock();
        const bool repeated = this->lastAlert && now - *this->lastAlert < ALERT_GAP;
        this->lastAlert     = now;
        if (repeated)
            return false;
    }
    return this->emit(wanted);
}

} // namespace aurore
