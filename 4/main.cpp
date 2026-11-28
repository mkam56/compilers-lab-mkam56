#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <vector>

struct Mixed { char a; int b; char c; double d; short e; };
struct __attribute__((packed)) PackedMixed {
    char a; int b; char c; double d; short e;
};
struct Particle { float x, y, z, vx, vy, vz; std::uint32_t color; };
struct SoA {
    std::vector<float> x, y, z, vx, vy, vz;
    std::vector<std::uint32_t> color;
    explicit SoA(std::size_t n): x(n), y(n), z(n), vx(n), vy(n), vz(n), color(n) {}
};

// Отдельные функции и noinline сохраняют одинаковые границы измеряемых шагов.
__attribute__((noinline)) void step_aos(std::vector<Particle>& p) {
    for (auto& v : p) { v.x += v.vx; v.y += v.vy; v.z += v.vz; }
}
__attribute__((noinline)) void step_soa(SoA& p) {
    for (std::size_t i = 0; i < p.x.size(); ++i) p.x[i] += p.vx[i];
    for (std::size_t i = 0; i < p.y.size(); ++i) p.y[i] += p.vy[i];
    for (std::size_t i = 0; i < p.z.size(); ++i) p.z[i] += p.vz[i];
}
template<class F> double measure(F step) {
    const auto start = std::chrono::steady_clock::now();
    step();
    return std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
}
int main() {
    std::cout << "Mixed size=" << sizeof(Mixed) << " align=" << alignof(Mixed)
              << " offsets=" << offsetof(Mixed,a) << ',' << offsetof(Mixed,b) << ','
              << offsetof(Mixed,c) << ',' << offsetof(Mixed,d) << ',' << offsetof(Mixed,e) << '\n';
    std::cout << "PackedMixed size=" << sizeof(PackedMixed) << " align=" << alignof(PackedMixed)
              << " offsets=" << offsetof(PackedMixed,a) << ',' << offsetof(PackedMixed,b) << ','
              << offsetof(PackedMixed,c) << ',' << offsetof(PackedMixed,d) << ',' << offsetof(PackedMixed,e) << '\n';
    PackedMixed packed{'a', 42, 'c', 3.5, 7};
    int* address = &packed.b; // Намеренно: диагностика адреса невыровненного поля.
    std::cout << "packed.b address=" << static_cast<void*>(address) << '\n';
    int safe_value;
    std::memcpy(&safe_value, reinterpret_cast<const char*>(&packed) + offsetof(PackedMixed,b), sizeof(safe_value));
    std::cout << "packed.b via memcpy=" << safe_value << '\n';

    constexpr std::size_t n = 10'000'000;
    std::vector<Particle> aos(n);
    SoA soa(n);
    for (std::size_t i = 0; i < n; ++i) {
        const float v = static_cast<float>(i % 1024);
        aos[i] = {v, v+1, v+2, 0.25f, 0.5f, 0.75f, 0xffu};
        soa.x[i]=v; soa.y[i]=v+1; soa.z[i]=v+2;
        soa.vx[i]=0.25f; soa.vy[i]=0.5f; soa.vz[i]=0.75f; soa.color[i]=0xffu;
    }
    step_aos(aos); step_soa(soa); // Прогрев, вне измерений.
    std::array<double, 5> ta{}, ts{};
    std::cout << "N=" << n << " Particle size=" << sizeof(Particle) << '\n';
    std::cout << std::fixed << std::setprecision(3);
    for (std::size_t r=0; r<ta.size(); ++r) {
        if (r%2 == 0) {
            ta[r]=measure([&]{step_aos(aos);}); ts[r]=measure([&]{step_soa(soa);});
        } else {
            ts[r]=measure([&]{step_soa(soa);}); ta[r]=measure([&]{step_aos(aos);});
        }
        std::cout << "run " << r+1 << ": AoS=" << ta[r] << " ms SoA=" << ts[r] << " ms\n";
    }
    double ca=0, cs=0;
    for (std::size_t i=0; i<n; ++i) {
        if (aos[i].x!=soa.x[i] || aos[i].y!=soa.y[i] || aos[i].z!=soa.z[i]
            || aos[i].vx!=soa.vx[i] || aos[i].vy!=soa.vy[i] || aos[i].vz!=soa.vz[i]
            || aos[i].color!=soa.color[i]) { std::cerr << "Mismatch at " << i << '\n'; return 1; }
        ca += double(aos[i].x)+aos[i].y+aos[i].z;
        cs += double(soa.x[i])+soa.y[i]+soa.z[i];
    }
    std::sort(ta.begin(),ta.end()); std::sort(ts.begin(),ts.end());
    std::cout << "median AoS=" << ta[2] << " ms SoA=" << ts[2] << " ms speedup=" << ta[2]/ts[2] << '\n';
    std::cout << "min AoS=" << ta[0] << " ms SoA=" << ts[0] << " ms\n";
    std::cout << "checksums AoS=" << ca << " SoA=" << cs << " all fields match\n";
}
