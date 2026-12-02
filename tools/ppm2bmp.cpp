// Converts a binary PPM (P6) to a 24-bit BMP, so PowerShell can turn it into a PNG quickly.
// Usage: ppm2bmp in.ppm out.bmp
#include <cstdio>
#include <cstdint>
#include <vector>
int main(int argc, char** argv) {
    if (argc < 3) return 1;
    FILE* f = fopen(argv[1], "rb");
    if (!f) return 1;
    int w, h, m;
    if (fscanf(f, "P6 %d %d %d", &w, &h, &m) != 3) return 1;
    fgetc(f);
    std::vector<unsigned char> p((size_t)w * h * 3);
    if (fread(p.data(), 1, p.size(), f) != p.size()) return 1;
    fclose(f);
    int row = (w * 3 + 3) & ~3;
    uint32_t size = 54 + (uint32_t)row * h;
    unsigned char hd[54] = {'B', 'M'};
    auto put = [&](int o, uint32_t v) { hd[o] = v; hd[o + 1] = v >> 8; hd[o + 2] = v >> 16; hd[o + 3] = v >> 24; };
    put(2, size); put(10, 54); put(14, 40); put(18, w); put(22, h); hd[26] = 1; hd[28] = 24; put(34, (uint32_t)row * h);
    FILE* o = fopen(argv[2], "wb");
    fwrite(hd, 1, 54, o);
    std::vector<unsigned char> r(row, 0);
    for (int y = h - 1; y >= 0; y--) {
        for (int x = 0; x < w; x++) { const unsigned char* s = &p[((size_t)y * w + x) * 3]; r[x * 3] = s[2]; r[x * 3 + 1] = s[1]; r[x * 3 + 2] = s[0]; }
        fwrite(r.data(), 1, row, o);
    }
    fclose(o);
    return 0;
}
