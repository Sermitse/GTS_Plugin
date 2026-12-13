#pragma once

namespace GTS {
    void PlayCrushSoundOnTiny(Actor* giant, Actor* tiny, bool StrongSound, float TinyScale, int extraCrushed = 0);
    void PlayCrushSound(Actor* giant, NiAVObject* node, bool StrongSound, float TinyScale);
    void PlayMatchingSound(Actor* giant, NiAVObject* node, bool strong, int crushed, float size, float TinyScale);
    void PlayMatchingSound_AtPosition(bool strong, int crushed, float size, float TinyScale, NiPoint3 pos);

    void PlaySingleCrushSound(Actor* giant, NiAVObject* node, int crushed, float size, float frequency);
    void PlaySingleCrushSound_AtPosition(int crushed, float frequency, NiPoint3 pos);
    void PlayMultiCrushSound(Actor* giant, NiAVObject* node, int crushed, float size, float frequency);
    void PlayMultiCrushSound_AtPosition(int crushed, float frequency, NiPoint3 pos);
    void PlayDefaultSound(Actor* giant, NiAVObject* node, int crushed, float frequency);
    void PlayDefaultSound_AtPosition(int crushed, float frequency, NiPoint3 pos);
}