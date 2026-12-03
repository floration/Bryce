// Heatmap cells for tools/ore_by_y.csv: one column per resource, one row per Y bin, colour = log10 of percent of all
// blocks (-4 .. +1). Writes a PPM of just the cells (cw x rh each, rows from the highest bin with anything down to the
// lowest) plus a text file listing the kept columns and the Y of each row, so tools/ore_by_y.ps1 can add labels.
// Usage: heat <in.csv> <out.ppm> <out_layout.txt> [cell width 34] [row height 3]
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc < 4) return 1;
    int cw = argc > 4 ? atoi(argv[4]) : 34, rh = argc > 5 ? atoi(argv[5]) : 3;
    std::ifstream in(argv[1]);
    std::string line;
    std::getline(in, line);
    std::vector<std::string> names;
    { std::stringstream s(line); std::string t; while (std::getline(s, t, ',')) names.push_back(t); }
    std::vector<int> ys;
    std::vector<std::vector<double>> v;
    while (std::getline(in, line)) {
        std::stringstream s(line); std::string t; std::vector<double> r;
        std::getline(s, t, ','); ys.push_back(atoi(t.c_str()));
        while (std::getline(s, t, ',')) r.push_back(atof(t.c_str()));
        v.push_back(r);
    }
    const char* skip[] = {"Dry grass", "Mushroom stem", "Red mushroom cap", "Brown mushroom cap", "Lush grass", "Sandy grass", "Peat"};
    std::vector<int> cols;
    for (size_t c = 1; c < names.size(); c++) {
        bool sk = false;
        for (auto* k : skip) sk |= names[c] == k;
        if (!sk) cols.push_back((int)c - 1);
    }
    int r0 = -1, r1 = -1;
    for (int r = 0; r < (int)v.size(); r++) {
        double s = 0; for (int c : cols) s += v[r][c];
        if (s > 0) { if (r0 < 0) r0 = r; r1 = r; }
    }
    r0 = std::max(0, r0 - 2); r1 = std::min((int)v.size() - 1, r1 + 2);
    int n = r1 - r0 + 1, W = (int)cols.size() * cw, H = n * rh;
    std::vector<unsigned char> img((size_t)W * H * 3, 0);
    const float st[5][3] = {{30, 40, 120}, {30, 150, 200}, {120, 210, 120}, {245, 220, 70}, {220, 60, 40}};
    for (int r = 0; r < n; r++)
        for (int ci = 0; ci < (int)cols.size(); ci++) {
            double p = v[r0 + r][cols[ci]];
            float rgb[3] = {32, 32, 38};
            if (p > 0) {
                float t = (float)((std::log10(p) + 4) / 5); t = std::max(0.f, std::min(1.f, t));
                float s = t * 4; int k = std::min(3, (int)s); float f = s - k;
                for (int j = 0; j < 3; j++) rgb[j] = st[k][j] + (st[k + 1][j] - st[k][j]) * f;
            }
            for (int yy = 0; yy < rh; yy++)
                for (int xx = 0; xx < cw - 2; xx++) {
                    size_t o = ((size_t)(r * rh + yy) * W + ci * cw + xx) * 3;
                    for (int j = 0; j < 3; j++) img[o + j] = (unsigned char)rgb[j];
                }
        }
    FILE* f = fopen(argv[2], "wb");
    fprintf(f, "P6 %d %d 255\n", W, H);
    fwrite(img.data(), 1, img.size(), f);
    fclose(f);
    FILE* L = fopen(argv[3], "w");
    fprintf(L, "%d %d %d %d\n", (int)cols.size(), n, cw, rh);
    for (int c : cols) fprintf(L, "%s\n", names[c + 1].c_str());
    for (int r = 0; r < n; r++) fprintf(L, "%d\n", ys[r0 + r]);
    fclose(L);
    printf("%d columns x %d rows -> %s\n", (int)cols.size(), n, argv[2]);
    return 0;
}
