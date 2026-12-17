#pragma once
#include "eiem_camera_animation.h"
#include <array>
#include <atomic>
#include <functional>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

// Immutable sample payloads are shared by clips and reload generations. INI
// owns bindings; a real game owner permits sampling. Declaration parsing and
// autoplay preparation do not read the sample payload.
namespace EiemAnimationSamples {
struct BoneBinding {
  size_t channel=0, node=0;
  std::string skeleton, path;
  bool operator==(const BoneBinding& other) const {
    return channel==other.channel&&node==other.node&&skeleton==other.skeleton&&path==other.path;
  }
};
struct Data {
  std::vector<std::vector<float>> scalar;
  std::vector<std::vector<std::array<float,10>>> bone;
  std::vector<BoneBinding> bindings;
  std::optional<EiemCameraAnimation::CurveData> cameraCurve;
};
struct Activity { std::atomic<size_t> owners{0}; };
struct Owner {
  std::shared_ptr<Activity> activity;
  explicit Owner(std::shared_ptr<Activity> value):activity(std::move(value)){++activity->owners;}
  ~Owner(){--activity->owners;}
  Owner(const Owner&)=delete;
  Owner& operator=(const Owner&)=delete;
};
class Source {
  struct PayloadCache {
    std::mutex mutex;
    std::weak_ptr<const Data> data;
  };
  std::shared_ptr<PayloadCache> payload_=std::make_shared<PayloadCache>();
  mutable std::mutex mutex_;
  mutable std::weak_ptr<const Data> cached_;
  mutable std::exception_ptr failure_;
public:
  std::string identity;
  std::vector<BoneBinding> bindings;
  std::shared_ptr<Activity> activity;
  std::function<Data()> read;
  std::vector<std::function<void(const Data&)>> validate;
  bool Active()const noexcept{return !activity||activity->owners.load()!=0;}
  // Before publication, share the decoded bytes but not validation or failures.
  void ReusePayloadFrom(const Source& old){
    if(identity==old.identity&&bindings==old.bindings)payload_=old.payload_;
  }
  std::shared_ptr<const Data> Open()const{
    std::lock_guard<std::mutex> lock(mutex_);
    if(failure_)std::rethrow_exception(failure_);
    if(auto result=cached_.lock())return result;
    try{
      std::shared_ptr<const Data> result;
      {
        std::lock_guard<std::mutex> payloadLock(payload_->mutex);
        result=payload_->data.lock();
        if(!result){result=std::make_shared<const Data>(read());payload_->data=result;}
      }
      for(const auto& check:validate)check(*result);
      cached_=result;
      return result;
    }catch(...){failure_=std::current_exception();throw;}
  }
  bool Loaded()const{std::lock_guard<std::mutex> lock(mutex_);return !cached_.expired();}
  void ClearFailure()const noexcept{std::lock_guard<std::mutex> lock(mutex_);failure_=nullptr;}
};
}
