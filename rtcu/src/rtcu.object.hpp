#pragma once

#include <assert.h>
#include <stdint.h>

#include <atomic>
#include <vector>

namespace rtcu {

template <typename T>
class RefCountedObj {
 public:
  RefCountedObj() : ref_count_(1) {}
  ~RefCountedObj() { assert(ref_count_.load() == 0); }

  RefCountedObj(const RefCountedObj &) = delete;
  RefCountedObj(const RefCountedObj &&) = delete;
  RefCountedObj &operator=(const RefCountedObj &) = delete;
  RefCountedObj &operator=(const RefCountedObj &&) = delete;

  void Retain() {
    assert(ref_count_.load(std::memory_order_relaxed) >= 1);
    ref_count_.fetch_add(1, std::memory_order_relaxed);
  }

  void Release() {
    assert(ref_count_.load(std::memory_order_relaxed) > 0);
    if (ref_count_.load(std::memory_order_acquire) == 1 ||
        ref_count_.fetch_sub(1, std::memory_order_acq_rel) == 1) {
      assert((ref_count_.store(0, std::memory_order_relaxed), true));
      static_cast<T *>(this)->DefaultDeleter();
    }
  }

  uint32_t GetRefCount() const { return ref_count_.load(); }

  bool IsUnique() const {
    return ref_count_.load(std::memory_order_acquire) == 1;
  }

 protected:
  void DefaultDeleter() { delete static_cast<T *>(this); }

 private:
  std::atomic<uint64_t> ref_count_;
};

#define OBJECT_VERSION 0xdeadbeef  // TODO

template <typename T, typename S>
struct descriptor {
  typedef T object_type;
  typedef S descriptor_type;

  descriptor() : obj_ver(OBJECT_VERSION) {
    static_assert(std::is_standard_layout<descriptor_type>::value,
                  "EX API requires objects to be standard layout.");
  }
  uint32_t obj_ver;
};

struct default_tag;
struct allow_empty_tag;

namespace detail {

template <typename T, typename D>
struct descriptor_traits {
  typedef T object_type;

  static void validate(D *d) {
    auto o = static_cast<typename D::object_type *>(d);
    assert(o && o->obj_ver == OBJECT_VERSION && dynamic_cast<object_type *>(o));
  }
};

template <typename D>
struct descriptor_traits<default_tag, D> {
  typedef typename D::object_type object_type;

  static void validate(D *d) { assert(d && d->obj_ver == OBJECT_VERSION); }
};

template <typename D>
struct descriptor_traits<allow_empty_tag, D> {
  typedef typename D::object_type object_type;

  static void validate(D *d) {
    if (!d) assert(d->obj_ver == OBJECT_VERSION);
  }
};

}  // namespace detail

template <typename T = default_tag, typename D>
typename detail::descriptor_traits<T, D>::object_type *to_obj(D *d) {
  if (d) detail::descriptor_traits<T, D>::validate(d);
  return static_cast<typename detail::descriptor_traits<T, D>::object_type *>(
      d);
}

template <typename O>
typename O::descriptor_type *to_handle(O *o) {
  return static_cast<typename O::descriptor_type *>(o);
}

template <typename T = default_tag, typename D>
std::vector<typename detail::descriptor_traits<T, D>::object_type *> to_objs(
    D **d, size_t n) {
  std::vector<typename detail::descriptor_traits<T, D>::object_type *> ret;
  ret.reserve(n);
  for (size_t i = 0; i < n; ++i) {
    ret.push_back(to_obj<T>(d[i]));
  }
  return ret;
}

template <typename O>
typename O::descriptor_type **to_handles(std::vector<O *> os) {
  typename O::descriptor_type **ret = (typename O::descriptor_type **)malloc(
      sizeof(typename O::descriptor_type *) * os.size());
  for (size_t i = 0; i < os.size(); ++i) {
    ret[i] = to_handle(os[i]);
  }
  return ret;
}

class Data;
class ToolChain;
class Executable;
class Kernel;

}  // namespace rtcu

struct rtcu_data : public rtcu::descriptor<rtcu::Data, rtcu_data> {};
struct rtcu_toolchain
    : public rtcu::descriptor<rtcu::ToolChain, rtcu_toolchain> {};
struct rtcu_executable
    : public rtcu::descriptor<rtcu::Executable, rtcu_executable> {};
struct rtcu_kernel : public rtcu::descriptor<rtcu::Kernel, rtcu_kernel> {};
