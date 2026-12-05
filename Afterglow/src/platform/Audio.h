#pragma once

#include "game/Footstep.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

struct IXAudio2;
struct IXAudio2MasteringVoice;
struct IXAudio2SourceVoice;
struct IXAudio2SubmixVoice;
struct IXAudio2Voice;

namespace ag
{
    // 배경음과 효과음을 별도 음성으로 재생하고 음량을 관리한다.
    class Audio
    {
    public:
        Audio() = default;
        ~Audio();
        Audio(const Audio&) = delete;
        Audio& operator=(const Audio&) = delete;

        void Initialize();
        void Shutdown();
        void PlayTitleAmbience();
        void PlayAmbience();
        void UpdateChaseMusic(bool chasing, float deltaSeconds);
        void PlayEscape();
        void PlayFootstep(const Footstep& footstep);
        void StopFootsteps();
        void Stop();
        void SetMusicVolume(float volume);
        void SetEffectsVolume(float volume);

    private:
        struct Track
        {
            IXAudio2SourceVoice* voice = nullptr;
            std::vector<unsigned char> samples;
            std::uint32_t loopBegin = 0;
            std::uint32_t loopLength = 0;
        };

        void LoadTrack(Track& track, const char* path, IXAudio2Voice* output = nullptr);
        static bool Play(const Track& track, bool loop);
        static void StopTrack(const Track& track);
        void ApplyMusicMix();

        IXAudio2* m_engine = nullptr;
        IXAudio2MasteringVoice* m_output = nullptr;
        IXAudio2SubmixVoice* m_effects = nullptr;
        Track m_titleAmbience;
        Track m_ambience;
        Track m_chaseMusic;
        Track m_escape;
        float m_musicVolume = 1.0f;
        float m_chaseMix = 0.0f;
        bool m_chasePlaying = false;
        static constexpr std::size_t FootstepSurfaceCount = static_cast<std::size_t>(FootstepSurface::Count);
        std::array<std::array<Track, 2>, FootstepSurfaceCount> m_footsteps;
        std::array<std::size_t, FootstepSurfaceCount> m_nextFootstep{};
        bool m_comInitialized = false;
    };
}
