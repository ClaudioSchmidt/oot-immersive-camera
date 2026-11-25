// sh build.sh menu-preview: loads the built DLL without the game and writes the menu's tabs as PNGs, painted by the
// CPU painter the Switch build uses. Usage: menu_preview.exe <dll> <out dir> [nx 0|1] [w] [h] [scale]
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>

typedef int (*PreviewFn)(int, int, int, float, unsigned long long, int, unsigned char*, double*, unsigned long long*, int*);

static uint32_t Crc(const unsigned char* p, size_t n) {
    static uint32_t tab[256];
    if (!tab[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t v = i; for (int k = 0; k < 8; k++) v = v & 1 ? 0xedb88320u ^ (v >> 1) : v >> 1; tab[i] = v; }
    uint32_t c = ~0u;
    for (size_t i = 0; i < n; i++) c = tab[(c ^ p[i]) & 255] ^ (c >> 8);
    return ~c;
}
static void Be32(std::vector<unsigned char>& v, uint32_t x) { for (int s = 24; s >= 0; s -= 8) v.push_back(static_cast<unsigned char>(x >> s)); }
static void Chunk(FILE* f, const char* type, const std::vector<unsigned char>& d) {
    std::vector<unsigned char> len; Be32(len, static_cast<uint32_t>(d.size()));
    fwrite(len.data(), 1, 4, f);
    std::vector<unsigned char> b(type, type + 4);
    b.insert(b.end(), d.begin(), d.end());
    fwrite(b.data(), 1, b.size(), f);
    std::vector<unsigned char> crc; Be32(crc, Crc(b.data(), b.size()));
    fwrite(crc.data(), 1, 4, f);
}
// RGB PNG, deflate "stored" blocks (no compression: no zlib needed)
static bool WritePng(const char* path, const unsigned char* rgba, int w, int h) {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    const unsigned char sig[8] = {0x89, 0x50, 0x4e, 0x47, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);
    std::vector<unsigned char> hd;
    Be32(hd, static_cast<uint32_t>(w)); Be32(hd, static_cast<uint32_t>(h));
    hd.push_back(8); hd.push_back(2); hd.push_back(0); hd.push_back(0); hd.push_back(0);
    Chunk(f, "IHDR", hd);
    std::vector<unsigned char> raw;
    raw.reserve(static_cast<size_t>(h) * (w * 3 + 1));
    for (int y = 0; y < h; y++) {
        raw.push_back(0);
        for (int x = 0; x < w; x++) { const unsigned char* p = rgba + (static_cast<size_t>(y) * w + x) * 4; raw.push_back(p[0]); raw.push_back(p[1]); raw.push_back(p[2]); }
    }
    std::vector<unsigned char> z = {0x78, 0x01};
    uint32_t s1 = 1, s2 = 0;
    for (unsigned char c : raw) { s1 = (s1 + c) % 65521; s2 = (s2 + s1) % 65521; }
    for (size_t i = 0; i < raw.size();) {
        size_t n = raw.size() - i > 65535 ? 65535 : raw.size() - i;
        z.push_back(i + n == raw.size() ? 1 : 0);
        z.push_back(static_cast<unsigned char>(n)); z.push_back(static_cast<unsigned char>(n >> 8));
        z.push_back(static_cast<unsigned char>(~n)); z.push_back(static_cast<unsigned char>(~n >> 8));
        z.insert(z.end(), raw.begin() + static_cast<long long>(i), raw.begin() + static_cast<long long>(i + n));
        i += n;
    }
    Be32(z, (s2 << 16) | s1);
    Chunk(f, "IDAT", z);
    Chunk(f, "IEND", {});
    return fclose(f) == 0;
}

int main(int argc, char** argv) {
    if (argc < 3) { printf("usage: menu_preview <dll> <out dir> [nx] [w] [h] [scale]\n"); return 255; }
    int nx = argc > 3 ? atoi(argv[3]) : 1, w = argc > 4 ? atoi(argv[4]) : 1152, h = argc > 5 ? atoi(argv[5]) : 994;
    float scale = argc > 6 ? static_cast<float>(atof(argv[6])) : 1.5f;
    HMODULE m = LoadLibraryA(argv[1]);
    if (!m) { printf("could not load %s (error %lu)\n", argv[1], GetLastError()); return 255; }
    PreviewFn fn = reinterpret_cast<PreviewFn>(reinterpret_cast<void*>(GetProcAddress(m, "HsfpMenuPreview")));
    if (!fn) { printf("HsfpMenuPreview not exported\n"); return 255; }
    std::vector<unsigned char> px(static_cast<size_t>(w) * h * 4);
    const char* const TAB[7] = {"start", "camera", "link", "actions", "items", "controls", "presets"};
    int bad = 0;
    for (int t = 0; t < 7; t++) {
        double ms = 0; unsigned long long hash = 0, hash2 = 0; int st[3] = {};
        int tris = fn(nx, w, h, scale, t ? 0x200 : 0, 4, px.data(), &ms, &hash, st);   // ZR: the next tab; 4 frames to settle
        fn(nx, w, h, scale, 0, 1, px.data(), &ms, &hash2, st);                          // one more: an idle menu must hash the same
        char path[600]; snprintf(path, sizeof path, "%s/%s-%s.png", argv[2], nx ? "nx" : "pc", TAB[t]);
        bool ok = WritePng(path, px.data(), w, h);
        size_t lit = 0;
        for (size_t i = 0; i < px.size(); i += 4) if (px[i] > 60 || px[i + 1] > 60 || px[i + 2] > 60) lit++;
        printf("%s: %d triangles (%d quads, %d glyphs, %d other), painted in %.2f ms, %zu bright pixels, idle hash %s%s\n", path, tris, st[0], st[1], st[2], ms, lit,
               hash == hash2 ? "steady" : "CHANGES", ok ? "" : " (NOT WRITTEN)");
        if (!ok || tris < 100 || lit < 1000) bad++;
    }
    if (bad) printf("menu preview: FAILED (%d)\n", bad); else printf("menu preview: 7 tabs ok\n");
    return bad;
}
