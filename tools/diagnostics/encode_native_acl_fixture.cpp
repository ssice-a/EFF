// Offline encoder for the opt-in native Clip fixture, using ACL 2.1 and RTM.
// Input order is defined by NativeAnimationClipChecks. No game DLL dependency.
#include <acl/compression/compress.h>
#include <acl/compression/track_array.h>
#include <acl/compression/transform_error_metrics.h>
#include <acl/core/ansi_allocator.h>

#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>

template<class T> T Read(std::istream& input) {
    T value{};
    if (!input.read(reinterpret_cast<char*>(&value), sizeof(value)))
        throw std::runtime_error("Truncated ACL fixture input");
    return value;
}

static float Value(std::istream& input) {
    const auto value = Read<float>(input);
    if (!std::isfinite(value)) throw std::runtime_error("Non-finite ACL fixture input");
    return value;
}

static void Compress(acl::ansi_allocator& allocator, const acl::track_array& tracks,
                     const acl::compression_settings& settings, const char* path) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) throw std::runtime_error("Cannot open ACL fixture output");
    if (tracks.get_num_tracks() == 0) return;
    acl::compressed_tracks* compressed = nullptr;
    acl::output_stats stats;
    const auto result = acl::compress_track_list(allocator, tracks, settings, compressed, stats);
    if (result.any()) throw std::runtime_error(result.c_str());
    const auto size = compressed->get_size();
    const auto validation = compressed->is_valid(true);
    if (!validation.any()) output.write(reinterpret_cast<const char*>(compressed), size);
    allocator.deallocate(compressed, size);
    if (validation.any()) throw std::runtime_error(validation.c_str());
    output.close();
    if (!output) throw std::runtime_error("Cannot write ACL fixture output");
}

int main(int argc, char** argv) try {
    if (argc != 4) throw std::runtime_error("Usage: encode_native_acl_fixture input transform-output scalar-output");
    std::ifstream input(argv[1], std::ios::binary);
    const auto transforms = Read<uint32_t>(input);
    const auto scalars = Read<uint32_t>(input);
    const auto frames = Read<uint32_t>(input);
    const auto rate = Value(input);
    if (!transforms || transforms > 16384 || scalars > 65535 || frames < 2 ||
        rate < 1 || rate > 480 || uint64_t(frames) * (10 * transforms + scalars) > 4'000'000)
        throw std::runtime_error("Invalid ACL fixture dimensions");

    acl::ansi_allocator allocator;
    acl::track_array_qvvf transformTracks(allocator, transforms);
    for (uint32_t i = 0; i < transforms; ++i) {
        acl::track_desc_transformf description;
        description.output_index = i;
        description.precision = 0.0001F;
        description.shell_distance = 0.1F;
        auto track = acl::track_qvvf::make_reserve(description, allocator, frames, rate);
        for (uint32_t frame = 0; frame < frames; ++frame) {
            float v[10];
            for (float& value : v) value = Value(input);
            track[frame] = rtm::qvv_set(rtm::quat_normalize(rtm::quat_set(v[3], v[4], v[5], v[6])),
                rtm::vector_set(v[0], v[1], v[2]), rtm::vector_set(v[7], v[8], v[9]));
        }
        transformTracks[i] = std::move(track);
    }

    acl::track_array_float1f scalarTracks(allocator, scalars);
    for (uint32_t i = 0; i < scalars; ++i) {
        acl::track_desc_scalarf description;
        description.output_index = i;
        description.precision = 0.00001F;
        auto track = acl::track_float1f::make_reserve(description, allocator, frames, rate);
        for (uint32_t frame = 0; frame < frames; ++frame) track[frame] = Value(input);
        scalarTracks[i] = std::move(track);
    }
    if (input.peek() != std::istream::traits_type::eof()) throw std::runtime_error("Unexpected ACL fixture input tail");
    acl::qvvf_transform_error_metric errorMetric;
    auto settings = acl::get_default_compression_settings();
    settings.optimize_loops = false;
    settings.error_metric = &errorMetric;
    settings.level = acl::compression_level8::medium;
    Compress(allocator, transformTracks, settings, argv[2]);
    settings.error_metric = nullptr;
    Compress(allocator, scalarTracks, settings, argv[3]);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
