// Standalone LLVM-shim for the DenseMap workbench. Replaces every llvm/*
// header that DenseMap.h / DenseMapInfo.h pulls in, with the minimum surface
// they actually use. Algorithm headers below stay byte-similar to upstream.

#ifndef OMC_DM_SHIM_H_V2
#define OMC_DM_SHIM_H_V2

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <type_traits>
#include <utility>

#define LLVM_LIKELY(x)   __builtin_expect(static_cast<bool>(x), 1)
#define LLVM_UNLIKELY(x) __builtin_expect(static_cast<bool>(x), 0)
#define LLVM_ABI
#define llvm_unreachable(msg) __builtin_unreachable()

namespace llvm {

// AlignOf.h:22-27, copied verbatim.
template <typename T, typename... Ts> struct AlignedCharArrayUnion {
  static constexpr std::size_t Align = std::max({alignof(T), alignof(Ts)...});
  alignas(Align) char buffer[std::max({sizeof(T), sizeof(Ts)...})];
};

// Type-trait helpers used by DenseMapBase::const_arg_type_t.
template <typename T> struct add_const_past_pointer {
  using type = std::conditional_t<std::is_pointer_v<T>,
                                  const std::remove_pointer_t<T> *, const T>;
};
template <typename T> struct const_pointer_or_const_ref {
  using type = std::conditional_t<std::is_pointer_v<T>,
                                  typename add_const_past_pointer<T>::type,
                                  const T &>;
};

// Epoch tracking — DenseMap inherits these but only invokes incrementEpoch().
// Stubs keep the inheritance hierarchy intact without runtime cost.
class DebugEpochBase {
public:
  void incrementEpoch() {}
  class HandleBase {
  public:
    HandleBase() = default;
    explicit HandleBase(const DebugEpochBase *) {}
  };
};

// ReverseIteration.h: always-false in the workbench.
template <class T> constexpr bool shouldReverseIterate() { return false; }

// MemAlloc.h: aligned new[]/delete[] backed by std::aligned_alloc.
static inline void *allocate_buffer(std::size_t Size, std::size_t Align) {
  if (Align < alignof(std::max_align_t))
    Align = alignof(std::max_align_t);
  std::size_t Padded = (Size + Align - 1) & ~(Align - 1);
  return std::aligned_alloc(Align, Padded);
}
static inline void deallocate_buffer(void *Ptr, std::size_t, std::size_t) {
  std::free(Ptr);
}

// MathExtras: minimal subset.
static inline uint64_t NextPowerOf2(uint64_t A) {
  A |= (A >> 1); A |= (A >> 2); A |= (A >> 4);
  A |= (A >> 8); A |= (A >> 16); A |= (A >> 32);
  return A + 1;
}
static inline constexpr bool isPowerOf2_64(uint64_t Value) {
  return Value && !(Value & (Value - 1));
}
static inline unsigned Log2_32_Ceil(uint32_t Value) {
  if (Value <= 1) return 0;
  return 32 - __builtin_clz(Value - 1);
}

// iterator_range / make_range / from_range_t — tiny stand-ins.
template <typename It> class iterator_range {
  It B, E;
public:
  iterator_range(It B, It E) : B(B), E(E) {}
  It begin() const { return B; }
  It end() const { return E; }
};
template <typename It> iterator_range<It> make_range(It B, It E) {
  return iterator_range<It>(B, E);
}
struct from_range_t { explicit from_range_t() = default; };
inline constexpr from_range_t from_range{};

// llvm::reverse(Range) — only referenced inside `if constexpr (false)` in the
// workbench but must still resolve.
template <typename R>
auto reverse(R &&Range) {
  return make_range(std::make_reverse_iterator(std::end(Range)),
                    std::make_reverse_iterator(std::begin(Range)));
}

} // namespace llvm

#endif
