#pragma once

#pragma warning(push, 0)
#include <acl/compression/compress.h>
#include <acl/compression/transform_error_metrics.h>
#pragma warning(pop)

namespace AuthorAnimationAcl {
using namespace EiemAnimationAcl;

inline void Append(D::Writer& writer, acl::ansi_allocator& allocator,
                   const acl::track_array& tracks, const acl::compression_settings& settings) {
 if (!tracks.get_num_tracks()) { writer.N(0); return; }
 acl::compressed_tracks* raw = nullptr;
 acl::output_stats stats;
 const auto result = acl::compress_track_list(allocator, tracks, settings, raw, stats);
 Require(!result.any(), result.c_str());
 auto release = [&allocator](acl::compressed_tracks* value) {
  allocator.deallocate(value, value->get_size());
 };
 std::unique_ptr<acl::compressed_tracks, decltype(release)> clip(raw, release);
 const auto size = clip->get_size();
 writer.N(size);
 const auto* bytes = reinterpret_cast<const unsigned char*>(clip.get());
 writer.b.insert(writer.b.end(), bytes, bytes + size);
}

inline Bytes Encode(const EiemAnimationSamples::Data& data, float rate) {
 const size_t bones = data.bone.size(), scalars = data.scalar.size();
 Require(bones || scalars, "ACL animation has no tracks");
 const size_t frames = bones ? data.bone.front().size() : data.scalar.front().size();
 CheckDimensions(bones, scalars, frames);
  Require(std::isfinite(rate) && rate >= 1.0F && rate <= 10000.0F, "ACL animation sample rate differs");
 D::Writer writer;
 writer.S(Format);
 writer.N(frames);
 writer.N(scalars);
 writer.N(bones);
 acl::ansi_allocator allocator;
 auto settings = acl::get_default_compression_settings();
 settings.optimize_loops = false;
 settings.keyframe_stripping = {};
 settings.level = acl::compression_level8::medium;
 {
  acl::track_array_float1f tracks(allocator, uint32_t(scalars));
  for (size_t i = 0; i < scalars; ++i) {
   const auto& values = data.scalar[i];
   Require(values.size() == frames, "ACL scalar timeline differs");
   const auto range = std::minmax_element(values.begin(), values.end());
   writer.D(*range.first);
   writer.D(*range.second);
   acl::track_desc_scalarf desc;
   desc.output_index = uint32_t(i);
   const double span = double(*range.second) - double(*range.first);
   desc.precision = float(std::clamp(span * 0.0005, 0.00001, 0.002));
   auto track = acl::track_float1f::make_reserve(desc, allocator, uint32_t(frames), rate);
   for (size_t frame = 0; frame < frames; ++frame) track[uint32_t(frame)] = values[frame];
   tracks[uint32_t(i)] = std::move(track);
  }
  Append(writer, allocator, tracks, settings);
 }
 {
  acl::qvvf_transform_error_metric metric;
  settings.error_metric = &metric;
  acl::track_array_qvvf tracks(allocator, uint32_t(bones));
  for (size_t i = 0; i < bones; ++i) {
   const auto& values = data.bone[i];
   Require(values.size() == frames, "ACL transform timeline differs");
   acl::track_desc_transformf desc;
   desc.output_index = uint32_t(i);
   desc.precision = 0.0001F;
   desc.shell_distance = 0.5F;
   auto track = acl::track_qvvf::make_reserve(desc, allocator, uint32_t(frames), rate);
   for (size_t frame = 0; frame < frames; ++frame) {
    const auto& v = values[frame];
    const auto q = rtm::quat_set(v[3], v[4], v[5], v[6]);
    Require(std::abs(rtm::scalar_cast(rtm::quat_length_squared(q)) - 1.0F) <= 0.001F &&
            v[7] > 0 && v[8] > 0 && v[9] > 0, "ACL animation transform differs");
    track[uint32_t(frame)] = rtm::qvv_set(rtm::quat_normalize(q),
        rtm::vector_set(v[0], v[1], v[2]), rtm::vector_set(v[7], v[8], v[9]));
   }
   tracks[uint32_t(i)] = std::move(track);
  }
  Append(writer, allocator, tracks, settings);
 }
 Require(writer.b.size() <= MaxFile, "ACL animation file exceeds 64 MiB");
 return std::move(writer.b);
}

inline Bytes Raw32(const EiemAnimationSamples::Data& data) {
 D::Writer writer;
 writer.S("EFF_ANIMATION_FLOAT32/1");
 auto append = [&](const auto& value) {
  const auto* bytes = reinterpret_cast<const unsigned char*>(&value);
  writer.b.insert(writer.b.end(), bytes, bytes + sizeof(value));
 };
 for (size_t kind = 0; kind < 2; ++kind) {
  if (!kind) {
   writer.N(data.scalar.size());
   for (const auto& track : data.scalar) {
    writer.N(track.size());
    for (const auto value : track) append(value);
   }
  } else {
   writer.N(data.bone.size());
   for (const auto& track : data.bone) {
    writer.N(track.size());
    for (const auto& value : track) append(value);
   }
  }
 }
 return std::move(writer.b);
}
}
