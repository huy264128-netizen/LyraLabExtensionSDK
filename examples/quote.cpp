#include <LyraLab/extension.hpp>

namespace {
constexpr char manifest[] = R"({
  "id": "quote",
  "name": "Markdown quote",
  "version": "1.0.0",
  "description": "Turn selected lines into a Markdown block quote.",
  "selectionActions": [{"name":"quote", "title":"Format as a quote"}]
})";

struct Style {
  const char *prefix = nullptr;
};

using StyleState = lyra::sdk::State<Style>;

int32_t LYRA_CALL setPrefix(LyraInitContextV1 *context) noexcept {
  auto *style = static_cast<Style *>(context->state);
  if (!style)
    return LYRA_ERROR;
  style->prefix = "> ";
  return LYRA_OK;
}

// Declaration order only breaks ties. The allocation runs first.
constexpr LyraInitV1 steps[]{LYRA_INIT(setPrefix),
                             LYRA_INIT_AT(-100, StyleState::create)};

lyra::sdk::Result quote(lyra::sdk::Call call) {
  const auto text = call.string("text");
  if (!call.isSelection() || call.name() != "quote" || !text)
    return {"Select text to quote.", true};
  const auto *style = call.state<Style>();
  if (!style || !style->prefix)
    return {"Quote style is not initialized.", true};
  std::string output = style->prefix;
  for (const char c : *text) {
    output += c;
    if (c == '\n')
      output += style->prefix;
  }
  return {output};
}
} // namespace

LYRA_EXTENSION_WITH_INIT_V1(manifest, steps, lyra::sdk::invoke<quote>,
                            StyleState::destroy)
