#include <LyraLab/extension.hpp>
#include <cstring>
#include <iostream>
#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace {
using lyra::sdk::view;

void check(bool ok, const char *message) {
  if (!ok)
    throw std::runtime_error(message);
}

// Resolve the same symbol a native host would load, including on Windows.
class Library {
public:
#ifdef _WIN32
  explicit Library(const char *path) : handle(LoadLibraryA(path)) {}
  ~Library() {
    if (handle)
      FreeLibrary(handle);
  }
  HMODULE handle;
#else
  explicit Library(const char *path)
      : handle(dlopen(path, RTLD_NOW | RTLD_LOCAL)) {}
  ~Library() {
    if (handle)
      dlclose(handle);
  }
  void *handle;
#endif
  Library(const Library &) = delete;
  Library &operator=(const Library &) = delete;

  const LyraExtensionV1 &descriptor() const {
    check(handle, "Could not load the example library");
#ifdef _WIN32
    const auto symbol = GetProcAddress(handle, LYRA_EXTENSION_ENTRY);
#else
    const auto symbol = dlsym(handle, LYRA_EXTENSION_ENTRY);
#endif
    check(symbol, "Missing C entry point");
    LyraExtensionQuery query;
    static_assert(sizeof(query) == sizeof(symbol));
    std::memcpy(&query, &symbol, sizeof(query));
    check(!query(0) && !query(2), "Unsupported ABI accepted");
    const auto *api = query(LYRA_EXTENSION_ABI_V1);
    check(api && api->structSize >= sizeof(*api) && api->invoke &&
              api->abiVersion == LYRA_EXTENSION_ABI_V1 &&
              api == query(LYRA_EXTENSION_ABI_V1),
          "Invalid or unstable descriptor");
    check(api->manifestJson.size <= LYRA_MAX_MANIFEST_BYTES &&
              view(api->manifestJson).find('\0') == std::string_view::npos,
          "Bad manifest size");
    return *api;
  }
};

struct Invocation {
  std::optional<std::string_view> text;
  std::string output;
  unsigned writes = 0;
  bool accept = true;

  static int32_t LYRA_CALL read(void *context, LyraStringView key,
                                LyraStringView *result) {
    const auto text = static_cast<Invocation *>(context)->text;
    if (!text || view(key) != "text")
      return 0;
    *result = {text->data(), uint32_t(text->size())};
    return 1;
  }

  static int32_t LYRA_CALL write(void *context, LyraStringView result) {
    auto &self = *static_cast<Invocation *>(context);
    ++self.writes;
    self.output = view(result);
    return self.accept;
  }

  LyraHostV1 host{
      sizeof(LyraHostV1), LYRA_EXTENSION_ABI_V1, nullptr, this, read, write};
  LyraCallV1 call{sizeof(LyraCallV1), LYRA_CALL_TOOL, LYRA_LITERAL("count"),
                  LYRA_LITERAL("{}")};

  void expect(LyraInvokeV1 invoke, int32_t expected, std::string_view result) {
    writes = 0;
    output.clear();
    check(invoke(&host, &call) == expected, "Incorrect status");
    check(writes == 1 && output == result,
          "Expected exactly one matching result");
  }
};

void textStats(const LyraExtensionV1 &api) {
  check(!api.initCount && !api.inits && !api.shutdown &&
            view(api.manifestJson).find("\"textstats\"") !=
                std::string_view::npos,
        "Incorrect C descriptor or embedded JSON");
  Invocation run;
  run.expect(api.invoke, LYRA_ERROR, "Expected a text argument.");
  run.text = "\xe4\xb8\x96\xe7\x95\x8c\r\nA\r";
  run.expect(api.invoke, LYRA_OK, "Characters: 6\nUTF-8 bytes: 10\nLines: 3");
  run.call.kind = LYRA_CALL_SELECTION;
  run.text = std::string_view("a\0b", 3);
  run.expect(api.invoke, LYRA_OK, "Characters: 3\nUTF-8 bytes: 3\nLines: 1");
  run.text = "";
  run.expect(api.invoke, LYRA_OK, "Characters: 0\nUTF-8 bytes: 0\nLines: 0");
}

void markdownQuote(const LyraExtensionV1 &api) {
  check(api.initCount == 2 && api.inits && api.shutdown &&
            api.inits[1].id < api.inits[0].id &&
            view(api.manifestJson).find("\"quote\"") != std::string_view::npos,
        "Incorrect C++ descriptor");
  Invocation run;
  for (const uint32_t index : {1u, 0u}) {
    const auto &step = api.inits[index];
    LyraInitContextV1 ctx{sizeof(ctx), api.abiVersion, step.id, index,
                          run.host.state};
    check(step.init && step.init(&ctx) == LYRA_OK && ctx.state, "Init failed");
    run.host.state = ctx.state;
  }
  run.call.name = LYRA_LITERAL("quote");
  run.text = "one\ntwo";
  run.expect(api.invoke, LYRA_ERROR, "Select text to quote.");
  run.call.kind = LYRA_CALL_SELECTION;
  run.expect(api.invoke, LYRA_OK, "> one\n> two");
  api.shutdown(run.host.state);
}

lyra::sdk::Result handler(lyra::sdk::Call call) {
  const auto text = call.string("text");
  if (!text)
    throw std::runtime_error("private detail");
  if (*text == "large" || *text == "limit")
    return {std::string(LYRA_MAX_RESULT_BYTES + (*text == "large"), 'x')};
  return {std::string(*text)};
}

void adapter() {
  struct Failing {
    Failing() { throw std::runtime_error("internal"); }
  };
  LyraInitContextV1 ctx{sizeof(ctx), LYRA_EXTENSION_ABI_V1, 0, 0, nullptr};
  check(lyra::sdk::State<Failing>::create(&ctx) == LYRA_ERROR && !ctx.state,
        "Failed constructor exposed state");
  using State = lyra::sdk::State<int>;
  check(State::create(&ctx) == LYRA_OK && ctx.state &&
            State::create(&ctx) == LYRA_ERROR,
        "State must be initialized once");
  State::destroy(ctx.state);
  State::destroy(nullptr);

  Invocation run;
  const auto invoke = lyra::sdk::invoke<handler>;
  run.expect(invoke, LYRA_ERROR, "Extension handler failed.");
  run.text = "large";
  run.expect(invoke, LYRA_ERROR, "Extension result exceeds 256 KiB.");
  run.text = "limit";
  run.expect(invoke, LYRA_OK, std::string(LYRA_MAX_RESULT_BYTES, 'x'));
  run.accept = false;
  run.text = "";
  run.expect(invoke, LYRA_ERROR, "");
  run.writes = 0;
  run.host.structSize = 0;
  check(invoke(&run.host, &run.call) == LYRA_ERROR && !run.writes,
        "Used an incomplete host table");
}
} // namespace

int main(int argc, char **argv) {
  try {
    if (argc == 1) {
      adapter();
    } else {
      check(argc == 3, "Expected an example name and path");
      const Library library(argv[2]);
      if (std::string_view(argv[1]) == "text_stats")
        textStats(library.descriptor());
      else
        markdownQuote(library.descriptor());
    }
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
