// Prints the glyph ids deva_shape.h produces for each line of stdin.
// tools/test/test_shape.py diffs this against HarfBuzz's own answer.
#include <cstdio>
#include <cstring>
#include "../../deva_shape.h"

int main() {
  char line[256];
  while (fgets(line, sizeof(line), stdin)) {
    line[strcspn(line, "\n")] = 0;
    if (!line[0]) continue;
    ShapedGlyph out[64];
    const uint8_t n = devaShape(line, out, 64);
    printf("%s\t", line);
    for (uint8_t i = 0; i < n; i++) printf("%s%u", i ? " " : "", out[i].gid);
    printf("\n");
  }
  return 0;
}
