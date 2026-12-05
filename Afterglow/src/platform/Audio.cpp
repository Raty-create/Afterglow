#include "platform/Audio.h"

#define NOMINMAX
#undef APIENTRY
#include <Windows.h>
#include <objbase.h>
#include <xaudio2.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <span>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "xaudio2.lib")

namespace ag
{
    namespace
    {
        std::uint32_t ReadChunkSize(const unsigned char* bytes)
        {
            std::uint32_t size;
            std::memcpy(&size, bytes, sizeof(size));
            return size;
        }

        bool ReadPcmWave(const char* path, WAVEFORMATEX& format, std::vector<unsigned char>& samples)
        {
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            const auto length = file.tellg();
            if (length < 12 || length > XAUDIO2_MAX_BUFFER_BYTES)
                return false;

            std::vector<unsigned char> bytes(static_cast<std::size_t>(length));
            file.seekg(0);
            if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))
                || std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
                return false;

            const std::size_t riffSize = ReadChunkSize(bytes.data() + 4);
            if (riffSize < 4 || riffSize > bytes.size() - 8)
                return false;
            const std::size_t end = 8 + riffSize;

            constexpr std::size_t pcmFormatSize = offsetof(WAVEFORMATEX, cbSize);
            std::span<const unsigned char> pcm;
            for (std::size_t offset = 12; end - offset >= 8;)
            {
                const unsigned char* chunk = bytes.data() + offset;
                const std::size_t size = ReadChunkSize(chunk + 4);
                offset += 8;
                if (size > end - offset)
                    return false;

                if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= pcmFormatSize)
                    std::memcpy(&format, bytes.data() + offset, pcmFormatSize);
                else if (std::memcmp(chunk, "data", 4) == 0)
                    pcm = { bytes.data() + offset, size };

                // RIFF 청크의 길이가 홀수면 다음 청크 앞에 패딩 1바이트가 붙는다.
                const std::size_t paddedSize = size + (size % 2);
                if (paddedSize > end - offset)
                    return false;
                offset += paddedSize;
            }

            if (format.wFormatTag != WAVE_FORMAT_PCM || format.nBlockAlign == 0 || pcm.empty()
                || pcm.size() % format.nBlockAlign != 0)
                return false;

            samples.assign(pcm.begin(), pcm.end());
            return true;
        }
    }

    Audio::~Audio()
    {
        Shutdown();
    }

    void Audio::Initialize()
    {
        if (m_engine)
            return;

        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        m_comInitialized = SUCCEEDED(com);
        if ((FAILED(com) && com != RPC_E_CHANGED_MODE) || FAILED(XAudio2Create(&m_engine))
            || FAILED(m_engine->CreateMasteringVoice(&m_output))
            || FAILED(m_engine->CreateSubmixVoice(&m_effects, 2, 44100)))
        {
            std::cerr << "Cannot initialize XAudio2\n";
            Shutdown();
            return;
        }

        LoadTrack(m_titleAmbience, "assets/audio/afterglow-title-ambience.wav");
        LoadTrack(m_ambience, "assets/audio/afterglow-ambience.wav");
        LoadTrack(m_escape, "assets/audio/escape.wav", m_effects);
        constexpr const char* footstepPaths[FootstepSurfaceCount][2] = {
            { "assets/audio/player-step-lab-1.wav", "assets/audio/player-step-lab-2.wav" },
            { "assets/audio/player-step-stone-1.wav", "assets/audio/player-step-stone-2.wav" }
        };
        for (std::size_t surface = 0; surface < m_footsteps.size(); ++surface)
            for (std::size_t variant = 0; variant < m_footsteps[surface].size(); ++variant)
                LoadTrack(m_footsteps[surface][variant], footstepPaths[surface][variant], m_effects);
    }

    void Audio::LoadTrack(Track& track, const char* path, IXAudio2Voice* output)
    {
        WAVEFORMATEX format{};
        XAUDIO2_SEND_DESCRIPTOR send{ 0, output };
        const XAUDIO2_VOICE_SENDS sends{ 1, &send };
        if (!ReadPcmWave(path, format, track.samples) || FAILED(m_engine->CreateSourceVoice(
            &track.voice, &format, 0, XAUDIO2_DEFAULT_FREQ_RATIO, nullptr, output ? &sends : nullptr)))
            std::cerr << "Cannot load sound: " << path << '\n';
    }

    void Audio::Play(const Track& track, bool loop)
    {
        if (!track.voice)
            return;

        XAUDIO2_BUFFER buffer{};
        buffer.Flags = XAUDIO2_END_OF_STREAM;
        buffer.AudioBytes = static_cast<UINT32>(track.samples.size());
        buffer.pAudioData = track.samples.data();
        buffer.LoopCount = loop ? XAUDIO2_LOOP_INFINITE : 0;
        if (SUCCEEDED(track.voice->SubmitSourceBuffer(&buffer)))
            track.voice->Start();
    }

    void Audio::StopTrack(const Track& track)
    {
        if (track.voice)
        {
            track.voice->Stop();
            track.voice->FlushSourceBuffers();
        }
    }

    void Audio::PlayTitleAmbience()
    {
        Stop();
        Play(m_titleAmbience, true);
    }

    void Audio::PlayAmbience()
    {
        Stop();
        m_nextFootstep.fill(0);
        Play(m_ambience, true);
    }

    void Audio::PlayEscape()
    {
        Stop();
        Play(m_escape, false);
    }

    void Audio::PlayFootstep(const Footstep& footstep)
    {
        const auto surface = static_cast<std::size_t>(footstep.surface);
        if (surface >= m_footsteps.size())
            return;

        auto& next = m_nextFootstep[surface];
        const auto& variants = m_footsteps[surface];
        const auto& track = variants[next];
        next = (next + 1) % variants.size();
        if (!track.voice)
            return;

        float gain = 0.48f;
        if (footstep.pace == FootstepPace::Sprint)
            gain = 0.72f;
        else if (footstep.pace == FootstepPace::Crouch)
            gain = 0.22f;

        StopTrack(track);
        track.voice->SetVolume(gain);
        Play(track, false);
    }

    void Audio::StopFootsteps()
    {
        for (const auto& variants : m_footsteps)
            for (const auto& track : variants)
                StopTrack(track);
    }

    void Audio::Stop()
    {
        StopTrack(m_titleAmbience);
        StopTrack(m_ambience);
        StopTrack(m_escape);
        StopFootsteps();
    }

    void Audio::SetMusicVolume(float volume)
    {
        if (m_titleAmbience.voice)
            m_titleAmbience.voice->SetVolume(volume);
        if (m_ambience.voice)
            m_ambience.voice->SetVolume(volume);
    }

    void Audio::SetEffectsVolume(float volume)
    {
        if (m_effects)
            m_effects->SetVolume(volume);
    }

    void Audio::Shutdown()
    {
        const auto releaseTrack = [](Track& track)
        {
            if (track.voice)
                track.voice->DestroyVoice();
            track = {};
        };
        releaseTrack(m_titleAmbience);
        releaseTrack(m_ambience);
        releaseTrack(m_escape);
        for (auto& variants : m_footsteps)
            for (auto& track : variants)
                releaseTrack(track);
        if (m_effects)
        {
            m_effects->DestroyVoice();
            m_effects = nullptr;
        }
        if (m_output)
        {
            m_output->DestroyVoice();
            m_output = nullptr;
        }
        if (m_engine)
        {
            m_engine->Release();
            m_engine = nullptr;
        }
        if (m_comInitialized)
        {
            CoUninitialize();
            m_comInitialized = false;
        }
    }
}
