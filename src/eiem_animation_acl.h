#pragma once
#include "eiem_animation_samples.h"
#include "eiem_runtime_author_directory.h"

namespace EiemAnimationAcl {
inline constexpr char Format[] = "EFF_ANIMATION_ACL/1";
inline constexpr size_t MaxValues = 32 * 1024 * 1024;
inline constexpr size_t MaxFile = 64 * 1024 * 1024;
#if defined(EIEM_SPLIT_TU_BUILD) && !defined(EIEM_IMPL_AUDIO_ANIM_MATH)
EiemAnimationSamples::Data Decode(EiemRuntimeAuthorDirectory::Reader& reader);
}
#else
}

#pragma warning(push, 0)
#include <acl/core/ansi_allocator.h>
#include <acl/core/variable_bit_rates.h>
#include <acl/decompression/decompress.h>
#pragma warning(pop)

namespace EiemAnimationAcl {
using namespace EiemDirectory;
namespace D = EiemRuntimeAuthorDirectory;
using acl::acl_impl::k_bit_rate_num_bits;

inline void CheckDimensions(size_t bones, size_t scalars, size_t frames) {
 Require(bones <= 16384 && scalars <= 65535 && (bones || scalars) && frames >= 2 &&
         frames <= MaxValues / (10 * bones + scalars), "ACL animation sample extent differs");
}

// Accept only the standalone ACL 2.1 layouts produced by our author encoder.
// ACL's hash check does not validate the internal offsets.
inline uint32_t Word(const unsigned char* bytes, size_t at) {
 uint32_t value;
 std::memcpy(&value, bytes + at, sizeof(value));
 return value;
}

inline void CheckScalar(const unsigned char* bytes, size_t size, size_t tracks, size_t frames) {
 Require(size >= 20 + 15 && Word(bytes, 4) == 20 && tracks <= size - 20 - 15,
         "ACL scalar metadata extent differs");
 size_t constants = 0, ranges = 0, bits = 0;
 for (size_t i = 0; i < tracks; ++i) {
  const auto rate = bytes[20 + i];
  Require(rate < std::size(k_bit_rate_num_bits), "ACL scalar bit rate differs");
  bits += k_bit_rate_num_bits[rate];
  constants += rate == 0;
  ranges += rate > 0 && rate < std::size(k_bit_rate_num_bits) - 1;
 }
 const size_t constantOffset = (20 + tracks + 3) & ~size_t(3);
 const size_t rangeOffset = constantOffset + constants * 4;
 const size_t animatedOffset = rangeOffset + ranges * 8;
 Require(Word(bytes, 0) == bits && Word(bytes, 8) == constantOffset &&
         Word(bytes, 12) == rangeOffset && Word(bytes, 16) == animatedOffset &&
         animatedOffset + (bits * frames + 7) / 8 + 15 == size,
         "ACL scalar buffer layout differs");
}

inline void CheckTransforms(const unsigned char* bytes, size_t size, size_t tracks, size_t frames, bool scale) {
 constexpr size_t header = 52;
 Require(size >= header + 16 + 15, "ACL transform header truncated");
 const size_t segmentCount = Word(bytes, 0);
 Require(segmentCount && segmentCount <= frames && segmentCount <= (size - header - 15) / 16,
         "ACL transform segment count differs");
 const size_t starts = segmentCount > 1 ? (segmentCount + 1) * 4 : 0;
 const size_t segments = header + starts;
 const size_t types = segments + 16 * segmentCount;
 const size_t wordsPerType = (tracks + 15) / 16;
 const size_t constants = types + (scale ? 3 : 2) * 4 * wordsPerType;
 Require(constants <= size - 15 && Word(bytes, 32) == UINT32_MAX &&
         Word(bytes, 36) == segments && Word(bytes, 40) == types && Word(bytes, 44) == constants,
         "ACL transform table offsets differ");
 std::array<size_t, 3> animated{}, constant{};
 for (size_t axis = 0; axis < (scale ? 3u : 2u); ++axis) {
  for (size_t i = 0; i < wordsPerType * 16; ++i) {
   const auto word = Word(bytes, types + 4 * (axis * wordsPerType + i / 16));
   const auto type = (word >> (30 - 2 * (i % 16))) & 3;
   Require(i < tracks ? type < 3 : type == 0, "ACL transform sub-track type differs");
   constant[axis] += type == 1;
   animated[axis] += type == 2;
  }
 }
 for (size_t axis = 0; axis < 3; ++axis)
  Require(Word(bytes, 8 + 4 * axis) == animated[axis] &&
          Word(bytes, 20 + 4 * axis) == constant[axis], "ACL transform channel count differs");
 const size_t paddedRotations = (animated[0] + 3) & ~size_t(3);
 const size_t formats = paddedRotations + animated[1] + animated[2];
 const size_t ranges = constants + 12 * (constant[0] + constant[1] + constant[2]);
 size_t data = ranges + 24 * (animated[0] + animated[1] + animated[2]);
 Require(Word(bytes, 4) == formats && Word(bytes, 48) == ranges && data <= size - 15,
         "ACL transform constant or range extent differs");
 if (starts)
  Require(Word(bytes, header) == 0 && Word(bytes, header + 4 * segmentCount) == UINT32_MAX,
          "ACL transform segment indices differ");
 size_t first = 0;
 for (size_t i = 0; i < segmentCount; ++i) {
  const size_t next = i + 1 == segmentCount ? frames : Word(bytes, header + 4 * (i + 1));
  const size_t segment = segments + 16 * i;
  Require(next > first && next <= frames && Word(bytes, segment + 12) == data &&
          formats <= size - 15 - data, "ACL transform segment extent differs");
  size_t bits = 0, rotationBits = 0, translationBits = 0;
  for (size_t j = 0; j < formats; ++j) {
   const auto rate = bytes[data + j];
   Require(rate <= 23 || rate == 31, "ACL transform bit rate differs");
   const auto width = 3u * (rate == 31 ? 32u : rate);
   if (j < animated[0]) rotationBits += width;
   else if (j >= paddedRotations && j < paddedRotations + animated[1]) translationBits += width;
   else if (j < paddedRotations) Require(!width, "ACL rotation padding differs");
   bits += width;
  }
  Require(Word(bytes, segment) == bits && Word(bytes, segment + 4) == rotationBits &&
          Word(bytes, segment + 8) == translationBits, "ACL transform bit extent differs");
  data = ((data + formats + 1) & ~size_t(1)) + (starts ? 6 * formats : 0);
  data = ((data + 3) & ~size_t(3)) + (bits * (next - first) + 7) / 8;
  Require(data <= size - 15, "ACL transform samples truncated");
  first = next;
 }
 // The last segment may leave alignment bytes before ACL's read-ahead padding.
 Require(size - 15 - data < 4, "ACL transform trailing bytes");
}

struct Buffer {
 acl::ansi_allocator allocator;
 void* storage = nullptr;
 size_t size = 0;
 Buffer(D::Reader& reader, size_t tracks, size_t frames, bool transform) {
  const auto extent = reader.N();
  Require(extent <= reader.b.size() - reader.p && (tracks ? extent >= 32 : extent == 0),
          "ACL animation buffer extent differs");
  if (!extent) return;
  size = size_t(extent);
  const auto* bytes = reader.b.data() + reader.p;
  Require(Word(bytes, 0) == size && Word(bytes, 16) == tracks &&
          Word(bytes, 20) == frames && bytes[12] == 10 && bytes[13] == 0 &&
          bytes[14] == uint8_t(acl::algorithm_type8::uniformly_sampled) &&
          bytes[15] == uint8_t(transform ? acl::track_type8::qvvf : acl::track_type8::float1f),
          "ACL animation track header differs");
  float sampleRate;
  std::memcpy(&sampleRate, bytes + 24, sizeof(sampleRate));
  Require(std::isfinite(sampleRate) && sampleRate >= 1.0F && sampleRate <= 10000.0F,
          "ACL animation sample rate differs");
  const auto flags = Word(bytes, 28);
  // The primary header ends immediately after misc_packed.
  Require(transform ? (flags & ~1u) == 0x23eu : flags == 0,
          "ACL animation track flags differ");
  if (transform) CheckTransforms(bytes + 32, size - 32, tracks, frames, (flags & 1) != 0);
  else CheckScalar(bytes + 32, size - 32, tracks, frames);
  storage = allocator.allocate(size, alignof(acl::compressed_tracks));
  std::memcpy(storage, bytes, size);
  reader.p += size;
 }
 Buffer(const Buffer&) = delete;
 ~Buffer() { if (storage) allocator.deallocate(storage, size); }
 const acl::compressed_tracks& Tracks() const {
  const auto& buffer = *static_cast<const acl::compressed_tracks*>(storage);
  const auto result = buffer.is_valid(true);
  Require(!result.any(), result.c_str());
  Require(std::isfinite(buffer.get_sample_rate()) && buffer.get_sample_rate() > 0,
          "ACL animation sample rate differs");
  return buffer;
 }
};

struct Writer : acl::track_writer {
 EiemAnimationSamples::Data& output;
 size_t frame = 0;
 explicit Writer(EiemAnimationSamples::Data& output) : output(output) {}
 void RTM_SIMD_CALL write_float1(uint32_t track, rtm::scalarf_arg0 value) {
  output.scalar[track][frame] = rtm::scalar_cast(value);
 }
 void RTM_SIMD_CALL write_rotation(uint32_t track, rtm::quatf_arg0 value) {
  rtm::quat_store(value, output.bone[track][frame].data() + 3);
 }
 void RTM_SIMD_CALL write_translation(uint32_t track, rtm::vector4f_arg0 value) {
  rtm::vector_store3(value, output.bone[track][frame].data());
 }
 void RTM_SIMD_CALL write_scale(uint32_t track, rtm::vector4f_arg0 value) {
  rtm::vector_store3(value, output.bone[track][frame].data() + 7);
 }
};

template<class Settings>
inline void DecodeBuffer(const Buffer& buffer, size_t frames, Writer& writer) {
 if (!buffer.storage) return;
 const auto& tracks = buffer.Tracks();
 acl::decompression_context<Settings> context;
 Require(context.initialize(tracks), "ACL animation decoder rejected tracks");
 for (writer.frame = 0; writer.frame < frames; ++writer.frame) {
  context.seek(float(writer.frame) / tracks.get_sample_rate(), acl::sample_rounding_policy::nearest);
  context.decompress_tracks(writer);
 }
}

#if defined(EIEM_SPLIT_TU_BUILD)
EiemAnimationSamples::Data Decode(D::Reader& reader) {
#else
inline EiemAnimationSamples::Data Decode(D::Reader& reader) {
#endif
 const auto frames = reader.N();
 const auto scalar = reader.N();
 const auto bone = reader.N();
 CheckDimensions(bone, scalar, frames);
 std::vector<std::pair<float, float>> limits;
 limits.reserve(scalar);
 for (size_t i = 0; i < scalar; ++i) {
  const auto lo = reader.D(), hi = reader.D();
  Require(lo >= -FLT_MAX && hi <= FLT_MAX && lo <= hi, "ACL scalar channel range differs");
  limits.emplace_back(float(lo), float(hi));
 }
 Buffer scalars(reader, scalar, frames, false);
 Buffer bones(reader, bone, frames, true);
 Require(reader.p == reader.b.size(), "ACL animation trailing bytes");
 EiemAnimationSamples::Data result;
 result.scalar.resize(scalar, std::vector<float>(frames));
 result.bone.resize(bone, std::vector<std::array<float, 10>>(frames));
 Writer writer(result);
 DecodeBuffer<acl::default_scalar_decompression_settings>(scalars, frames, writer);
 DecodeBuffer<acl::default_transform_decompression_settings>(bones, frames, writer);
 for (size_t i = 0; i < scalar; ++i)
  for (auto& value : result.scalar[i]) {
   Require(std::isfinite(value), "ACL scalar sample is not finite");
   value = std::clamp(value, limits[i].first, limits[i].second);
  }
 return result;
}
}
#endif
