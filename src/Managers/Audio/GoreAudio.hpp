#pragma once

namespace GTS {
    void PlayCrushSoundOnTiny(Actor* giant, Actor* tiny, bool StrongSound, float TinyScale, int extraCrushed = 0);
    void PlayCrushSound(Actor* giant, NiAVObject* node, bool StrongSound, float TinyScale);
    void PlayMatchingSound(Actor* giant, NiAVObject* node, bool strong, int crushed, float size, float TinyScale);
    void PlayMatchingSound_OnTiny(Actor* tiny, bool strong, int crushed, float size, float TinyScale);

    void PlaySingleCrushSound(Actor* giant, NiAVObject* node, int crushed, float size, float frequency);
    void PlaySingleCrushSound_OnTiny(Actor* tiny, int crushed, float frequency);
    void PlayMultiCrushSound(Actor* giant, NiAVObject* node, int crushed, float size, float frequency);
    void PlayMultiCrushSound_OnTiny(Actor* tiny, int crushed, float frequency);
    void PlayDefaultSound(Actor* giant, NiAVObject* node, int crushed, float frequency);
    void PlayDefaultSound_OnTiny(Actor* tiny, int crushed, float frequency);
}