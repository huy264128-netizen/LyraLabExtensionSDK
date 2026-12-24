#include <LyraLab/extension.h>
#include <LyraLab/manifest.h>
#include <stdio.h>

static int32_t LYRA_CALL countText(const LyraHostV1 *host,
                                   const LyraCallV1 *call) {
  const LyraStringView key = LYRA_LITERAL("text");
  LyraStringView text;
  char buffer[128];
  unsigned int characters = 0, lines = 0;
  if (!host || !call || host->structSize < sizeof(*host) ||
      call->structSize < sizeof(*call) ||
      host->abiVersion != LYRA_EXTENSION_ABI_V1 || !host->readString ||
      !host->writeResult)
    return LYRA_ERROR;
  if (!host->readString(host->context, key, &text)) {
    const LyraStringView error = LYRA_LITERAL("Expected a text argument.");
    host->writeResult(host->context, error);
    return LYRA_ERROR;
  }
  if (text.size)
    lines = 1;
  for (uint32_t i = 0; i < text.size; ++i) {
    const unsigned char c = (unsigned char)text.data[i];
    if ((c & 0xc0) != 0x80)
      ++characters;
    if (c == '\n' ||
        (c == '\r' && (i + 1 == text.size || text.data[i + 1] != '\n')))
      ++lines;
  }
  const int n = snprintf(buffer, sizeof(buffer),
                         "Characters: %u\nUTF-8 bytes: %u\nLines: %u",
                         characters, (unsigned int)text.size, lines);
  const LyraStringView result = {buffer, (uint32_t)n};
  return host->writeResult(host->context, result) ? LYRA_OK : LYRA_ERROR;
}

LYRA_EXTENSION_V1(lyraManifest, countText)
