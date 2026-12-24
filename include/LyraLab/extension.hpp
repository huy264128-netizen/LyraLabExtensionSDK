#pragma once

#include "extension.h"
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>

namespace lyra::sdk {
inline std::string_view view(LyraStringView text) noexcept {
  return text.data ? std::string_view(text.data, text.size)
                   : std::string_view{};
}

// Use the same T for all stages of a given extension. The pointer remains
// owned by the library that created it, including after a failed init.
template <class T> struct State {
  static int32_t LYRA_CALL create(LyraInitContextV1 *context) noexcept {
    if (!context || context->structSize < sizeof(*context) ||
        context->abiVersion != LYRA_EXTENSION_ABI_V1 || context->state)
      return LYRA_ERROR;
    try {
      context->state = new T();
      return LYRA_OK;
    } catch (...) {
      return LYRA_ERROR;
    }
  }

  static void LYRA_CALL destroy(void *state) noexcept {
    static_assert(std::is_nothrow_destructible_v<T>,
                  "Extension state destructors must not throw");
    delete static_cast<T *>(state);
  }
};

struct Call {
  const LyraHostV1 &host;
  const LyraCallV1 &input;

  bool isSelection() const noexcept {
    return input.kind == LYRA_CALL_SELECTION;
  }
  std::string_view name() const noexcept { return view(input.name); }
  std::string_view arguments() const noexcept {
    return view(input.argumentsJson);
  }

  template <class T> T *state() const noexcept {
    return static_cast<T *>(host.state);
  }

  std::optional<std::string_view> string(std::string_view key) const noexcept {
    LyraStringView value{};
    if (host.readString && key.size() <= LYRA_MAX_ARGUMENT_BYTES &&
        host.readString(host.context, {key.data(), uint32_t(key.size())},
                        &value) &&
        (value.data || !value.size))
      return view(value);
    return std::nullopt;
  }
};

struct Result {
  std::string text;
  bool isError = false;
};

template <Result (*Handler)(Call)>
int32_t LYRA_CALL invoke(const LyraHostV1 *host,
                         const LyraCallV1 *call) noexcept {
  if (!host || !call || host->structSize < sizeof(*host) ||
      call->structSize < sizeof(*call) ||
      host->abiVersion != LYRA_EXTENSION_ABI_V1 || !host->writeResult ||
      !call->name.data || !call->name.size || !call->argumentsJson.data ||
      call->argumentsJson.size > LYRA_MAX_ARGUMENT_BYTES ||
      (call->kind != LYRA_CALL_TOOL && call->kind != LYRA_CALL_SELECTION))
    return LYRA_ERROR;
  try {
    const auto result = Handler({*host, *call});
    if (result.text.size() > LYRA_MAX_RESULT_BYTES) {
      host->writeResult(host->context,
                        LYRA_LITERAL("Extension result exceeds 256 KiB."));
      return LYRA_ERROR;
    }
    const auto accepted = host->writeResult(
        host->context, {result.text.data(), uint32_t(result.text.size())});
    return accepted && !result.isError ? LYRA_OK : LYRA_ERROR;
  } catch (...) {
    // Keep exceptions and implementation details inside the extension.
    host->writeResult(host->context, LYRA_LITERAL("Extension handler failed."));
    return LYRA_ERROR;
  }
}
} // namespace lyra::sdk
