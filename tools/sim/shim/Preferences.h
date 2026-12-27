#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

// Two hosts, two behaviours. The screen simulator wants every render to
// start from pet.h's defaults, so it keeps nothing. The emulator is
// pretending to be the device, and the device has NVS - so it writes
// each key to a file under tools/emu/nvs/ and the pet survives a
// restart, decay included.
class Preferences {
 public:
  bool begin(const char *ns, bool) {
    _ns = ns ? ns : "app";
    return true;
  }

#ifdef EMU_HOST
  size_t getBytes(const char *key, void *out, size_t len) {
    FILE *f = fopen(path(key).c_str(), "rb");
    if (!f) return 0;
    const size_t n = fread(out, 1, len, f);
    fclose(f);
    return n;
  }

  size_t putBytes(const char *key, const void *in, size_t n) {
    FILE *f = fopen(path(key).c_str(), "wb");
    if (!f) return 0;
    const size_t w = fwrite(in, 1, n, f);
    fclose(f);
    return w;
  }
#else
  size_t getBytes(const char *, void *, size_t) { return 0; }
  size_t putBytes(const char *, const void *, size_t n) { return n; }
#endif

 private:
  std::string _ns = "app";
  std::string path(const char *key) const {
    return "tools/emu/nvs/" + _ns + "." + key + ".bin";
  }
};
