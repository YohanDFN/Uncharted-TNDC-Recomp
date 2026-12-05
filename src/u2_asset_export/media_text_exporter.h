#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>

struct U2AssetPhase4Stats {
    size_t text_json_written{0};
    size_t font_png_written{0};
    size_t dc_json_written{0};
    size_t xvag_decoded{0};
    size_t vag_decoded{0};
    size_t audio_failed{0};
    size_t bsf_converted{0};
    size_t bsf_failed{0};
};

// Decodes a PS4 .xvag (ATRAC9) file to standard 16-bit PCM .wav.
bool u2_export_DecodeXvagToWav(const std::filesystem::path &xvag_path,
                               const std::filesystem::path &wav_path);

// Decodes a PS-ADPCM .vag file to standard 16-bit PCM .wav.
bool u2_export_DecodeVagToWav(const std::filesystem::path &vag_path,
                              const std::filesystem::path &wav_path);

// Exports menu.bin, text1/ps4/*, fonts (PNG + JSON), and DC00 metadata (dc1/dc2 -> JSON).
bool u2_export_ExtractTextAndDc(const char *host_u2data_main_dir,
                                const char *out_dir,
                                U2AssetPhase4Stats *stats = nullptr);

// Decodes all .xvag and .vag files in sound1/ to .wav in out_dir.
bool u2_export_ExtractAllAudio(const char *host_u2data_main_dir,
                               const char *out_dir,
                               U2AssetPhase4Stats *stats = nullptr);

// Converts all .bsf (raw H.264 Annex-B) in movie1/ps4/ to .mp4 (or .h264 fallback).
bool u2_export_ExtractAllMovies(const char *host_u2data_main_dir,
                                const char *out_dir,
                                U2AssetPhase4Stats *stats = nullptr);

// Runs full Phase 4 extraction into out_root/{text,dc,audio,movies}/.
bool u2_export_ExtractPhase4All(const char *host_u2data_main_dir,
                                const char *out_root,
                                U2AssetPhase4Stats *out_stats = nullptr);
