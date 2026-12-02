module heatmap.tests;

import std;
import heatmap;

namespace heatmap::tests {

namespace {

struct AssertionFailure final : std::runtime_error {
    using std::runtime_error::runtime_error;
};

void expect(
    bool condition,
    std::string_view message = "условие не выполнено",
    std::source_location loc = std::source_location::current()
) {
    if (!condition) {
        std::ostringstream oss;
        oss << loc.file_name() << ':' << loc.line() << ": " << message;
        throw AssertionFailure(oss.str());
    }
}

template <typename T, typename U>
void expectEq(
    const T& actual,
    const U& expected,
    std::source_location loc = std::source_location::current()
) {
    if (!(actual == expected)) {
        std::ostringstream oss;
        oss << loc.file_name() << ':' << loc.line()
            << ": получено " << actual << ", ожидалось " << expected;
        throw AssertionFailure(oss.str());
    }
}

template <typename ExceptionType, typename Callable>
void expectThrows(
    Callable&& fn,
    std::string_view message = "ожидалось исключение",
    std::source_location loc = std::source_location::current()
) {
    try {
        std::forward<Callable>(fn)();
    } catch (const ExceptionType&) {
        return;
    } catch (const std::exception& ex) {
        std::ostringstream oss;
        oss << loc.file_name() << ':' << loc.line() << ": неожиданное исключение: " << ex.what();
        throw AssertionFailure(oss.str());
    }
    expect(false, message, loc);
}

class MemoryLogger final : public ILogger {
public:
    void log(std::string_view message) override { messages_.emplace_back(message); }

    [[nodiscard]] bool contains(std::string_view needle) const noexcept {
        return std::ranges::any_of(messages_, [&](const std::string& msg) {
            return msg.find(needle) != std::string::npos;
        });
    }

private:
    std::vector<std::string> messages_;
};

std::filesystem::path makeTempTestDir(std::string_view suffix) {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / ("lab21var2_test_" + std::string(suffix));
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

void testCheckedMathAndContribution() {
    constexpr std::uint64_t kMaxU64 = std::numeric_limits<std::uint64_t>::max();
    constexpr std::int64_t kMinI64 = std::numeric_limits<std::int64_t>::min();
    constexpr std::int64_t kMaxI64 = std::numeric_limits<std::int64_t>::max();

    expectEq(absDiffI64(5, 2), 3ULL);
    expectEq(absDiffI64(2, 5), 3ULL);
    expectEq(absDiffI64(kMaxI64, kMinI64), kMaxU64);
    expectEq(absDiffI64(kMinI64, kMaxI64), kMaxU64);

    expectEq(checkedAddU64(10, 20), 30ULL);
    expectThrows<std::overflow_error>([] { (void)checkedAddU64(kMaxU64, 1); }, "add overflow");
    expectEq(checkedMulU64(0, kMaxU64), 0ULL);
    expectEq(checkedMulU64(7, 6), 42ULL);
    expectThrows<std::overflow_error>([] { (void)checkedMulU64(kMaxU64 / 2 + 1, 2); }, "mul overflow");

    const HeatSource src{ .sx = 2, .sy = 3, .radius = 4, .intensity = 5 };
    expectEq(computeSourceContribution(src, 0), 25ULL);
    expectEq(computeSourceContribution(src, 2), 15ULL);
    expectEq(computeSourceContribution(src, 4), 5ULL);
    expectEq(computeSourceContribution(src, 5), 0ULL);

    expectEq(computeSourceContribution(HeatSource{ .radius = 0, .intensity = 7 }, 0), 7ULL);
    expectEq(computeSourceContribution(HeatSource{ .radius = 0, .intensity = 7 }, 1), 0ULL);
    expectEq(computeSourceContribution(HeatSource{ .radius = 10, .intensity = 0 }, 0), 0ULL);

    expectThrows<std::overflow_error>(
        [] { (void)computeSourceContribution(HeatSource{ .radius = kMaxU64, .intensity = 1 }, 0); },
        "overflow R + 1"
    );
    expectThrows<std::overflow_error>(
        [] { (void)computeSourceContribution(HeatSource{ .radius = 5, .intensity = kMaxU64 / 2 }, 0); },
        "overflow A * (R + 1)"
    );

    expect(!clampAxisRange(kMinI64, 10, 100).has_value(), "далеко слева");
    expect(!clampAxisRange(150, 10, 100).has_value(), "далеко справа");
    const auto leftClip = clampAxisRange(-2, 3, 10);
    expect(leftClip.has_value() && leftClip->first == 0uz && leftClip->second == 1uz, "clip слева");
    const auto rightClip = clampAxisRange(12, 3, 10);
    expect(rightClip.has_value() && rightClip->first == 9uz && rightClip->second == 9uz, "clip справа");
}

void testHeatmapInvariantsAndRgb() {
    expectThrows<std::invalid_argument>([] { (void)Heatmap(0, 5); }, "width == 0");
    expectThrows<std::invalid_argument>([] { (void)Heatmap(5, 0); }, "height == 0");
    expectThrows<std::invalid_argument>(
        [] { (void)Heatmap(std::numeric_limits<std::size_t>::max(), 2); },
        "overflow width * height"
    );

    Heatmap map(3, 2);
    expectEq(map.width(), 3uz);
    expectEq(map.height(), 2uz);
    expectEq(map.cellCount(), 6uz);
    expectEq(map.minIntensity(), 0ULL);
    expectEq(map.maxIntensity(), 0ULL);

    map.set(2, 1, 15);
    map.addChecked(2, 1, 5);
    expectEq(map.at(2, 1), 20ULL);
    expectEq(map.maxIntensity(), 20ULL);

    expectThrows<std::out_of_range>([&map] { (void)map.at(3, 0); }, "x oob");
    expectThrows<std::out_of_range>([&map] { (void)map.at(0, 2); }, "y oob");
    expectThrows<std::overflow_error>(
        [&map] { map.addChecked(2, 1, std::numeric_limits<std::uint64_t>::max()); },
        "addChecked overflow"
    );

    constexpr std::uint64_t kMaxU64 = std::numeric_limits<std::uint64_t>::max();
    expectEq(intensityToRgb(0, 0), RgbColor{ 0, 0, 0 });
    expectEq(intensityToRgb(0, 100), RgbColor{ 0, 0, 0 });
    expectEq(intensityToRgb(100, 100), RgbColor{ 255, 0, 0 });
    expectEq(intensityToRgb(50, 100), RgbColor{ 127, 0, 0 });
    expectEq(intensityToRgb(kMaxU64, kMaxU64), RgbColor{ 255, 0, 0 });
    expectEq(intensityToRgb(kMaxU64 / 2, kMaxU64), RgbColor{ 127, 0, 0 });
}

void testReferenceTaskAcrossModes() {
    const AppConfig refCfg = makeReferenceConfig();
    const std::array<std::array<std::uint64_t, 5>, 5> expected = {{
        { 3,  6,  3,  5,  0 },
        { 6,  9, 13, 13,  5 },
        { 3,  8,  7,  7,  0 },
        { 2,  7,  6,  4,  2 },
        { 0,  2,  4,  2,  0 }
    }};

    auto verify = [&](const Heatmap& map, const ExecutionReport& report) {
        for (std::size_t y = 0; y < 5; ++y) {
            for (std::size_t x = 0; x < 5; ++x) {
                expectEq(map.at(x, y), expected[y][x]);
            }
        }
        const IntensityStats st = map.stats();
        expectEq(st.min, 0ULL);
        expectEq(st.max, 13ULL);
        expectEq(st.sum, 117ULL);
        expect(!st.sumOverflowed, "sumOverflowed == false");
        expectEq(report.expectedTotalSum, 117ULL);
    };

    Heatmap singleMap(refCfg.width, refCfg.height);
    const SingleThreadCalculator singleCalc;
    verify(singleMap, singleCalc.compute(singleMap, refCfg.sources, 1));

    const SynchronizedParallelCalculator syncCalc;
    for (const std::size_t threads : { 1uz, 2uz, 4uz, 8uz }) {
        Heatmap syncMap(refCfg.width, refCfg.height);
        verify(syncMap, syncCalc.compute(syncMap, refCfg.sources, threads));
        expect(syncMap == singleMap, "sync == single");
        expectEq(syncMap.checksum(), singleMap.checksum());
    }
}

void testReproducibilityParallelAndOverflow() {
    std::vector<HeatSource> sources;
    sources.reserve(40);
    for (std::size_t i = 0; i < 40; ++i) {
        sources.push_back(HeatSource{
            .sx = static_cast<std::int64_t>((i * 7) % 90) - 5,
            .sy = static_cast<std::int64_t>((i * 11) % 90) - 5,
            .radius = 25 + (i % 15),
            .intensity = 1 + (i % 5)
        });
    }

    const SingleThreadCalculator singleCalc;
    const UnsynchronizedParallelCalculator unsyncCalc;
    const SynchronizedParallelCalculator syncCalc;

    Heatmap single1(80, 80), single2(80, 80);
    const ExecutionReport r1 = singleCalc.compute(single1, sources, 1);
    (void)singleCalc.compute(single2, sources, 1);
    expect(single1 == single2, "single воспроизводим");
    expectEq(r1.expectedTotalSum, single1.stats().sum);

    for (const std::size_t threads : { 2uz, 4uz, 8uz }) {
        Heatmap syncMap(80, 80);
        const ExecutionReport rs = syncCalc.compute(syncMap, sources, threads);
        expect(syncMap == single1, "sync побитово равен single");
        expectEq(rs.threadsUsed, threads);
    }

    Heatmap unsyncMap(80, 80);
    const ExecutionReport ru = unsyncCalc.compute(unsyncMap, sources, 4);
    expectEq(ru.threadsUsed, 4uz);
    expectEq(ru.threadStats.size(), 4uz);
    expectEq(ru.expectedTotalSum, single1.stats().sum);

    Heatmap small(4, 4);
    expectThrows<std::invalid_argument>([&] { (void)syncCalc.compute(small, sources, 0); }, "sync threads=0");
    expectThrows<std::invalid_argument>([&] { (void)unsyncCalc.compute(small, sources, 0); }, "unsync threads=0");

    // Проброс std::overflow_error из рабочих потоков.
    constexpr std::uint64_t kMaxU64 = std::numeric_limits<std::uint64_t>::max();
    const std::vector<HeatSource> overflowing = {
        HeatSource{ .sx = 1, .sy = 1, .radius = 0, .intensity = kMaxU64 - 5 },
        HeatSource{ .sx = 1, .sy = 1, .radius = 0, .intensity = 10 }
    };
    Heatmap mOverflow(3, 3);
    expectThrows<std::overflow_error>([&] { (void)singleCalc.compute(mOverflow, overflowing, 1); }, "single overflow");
    expectThrows<std::overflow_error>([&] { (void)syncCalc.compute(mOverflow, overflowing, 2); }, "sync overflow");
}

void testWritersCliAndRunner() {
    const std::filesystem::path dir = makeTempTestDir("io_cli_runner");

    // Matrix и PPM (P6), включая случай M == 0 (все чёрные).
    Heatmap map(2, 2);
    map.set(1, 0, 5);
    map.set(0, 1, 10);
    map.set(1, 1, 10);

    const std::filesystem::path matrixPath = dir / "matrix.txt";
    const std::filesystem::path ppmPath = dir / "map.ppm";
    const MatrixFileWriter matrixWriter;
    const PpmFileWriter ppmWriter;
    matrixWriter.write(map, matrixPath);
    ppmWriter.write(map, ppmPath);

    std::ifstream mIn(matrixPath);
    std::string mText((std::istreambuf_iterator<char>(mIn)), std::istreambuf_iterator<char>());
    expectEq(mText, std::string("0 5\n10 10\n"));

    std::ifstream pIn(ppmPath, std::ios::binary);
    std::string pBytes((std::istreambuf_iterator<char>(pIn)), std::istreambuf_iterator<char>());
    const std::string hdr = "P6\n2 2\n255\n";
    expectEq(pBytes.size(), hdr.size() + 12uz);
    expectEq(pBytes.substr(0, hdr.size()), hdr);
    const std::size_t off = hdr.size();
    expectEq(static_cast<unsigned>(static_cast<unsigned char>(pBytes[off + 0])), 0u);
    expectEq(static_cast<unsigned>(static_cast<unsigned char>(pBytes[off + 3])), 127u);
    expectEq(static_cast<unsigned>(static_cast<unsigned char>(pBytes[off + 6])), 255u);

    const std::filesystem::path zeroPpm = dir / "zero.ppm";
    ppmWriter.write(Heatmap(2, 1), zeroPpm);
    std::ifstream zIn(zeroPpm, std::ios::binary);
    std::string zBytes((std::istreambuf_iterator<char>(zIn)), std::istreambuf_iterator<char>());
    expectEq(zBytes, std::string("P6\n2 1\n255\n\0\0\0\0\0\0", 17));

    // Парсинг конфига, переопределение через CLI и валидация ошибок.
    const std::filesystem::path cfgPath = dir / "sample.cfg";
    {
        std::ofstream out(cfgPath);
        out << "# Комментарий\nwidth 12\nheight 8\nmode sync\nthreads 3\n"
            << "matrix_out out_m.txt\nppm_out out_p.ppm\nsource 2 3 4 5\nsource -1 0 2 1\n";
    }
    const AppConfig fileCfg = parseConfigFile(cfgPath);
    expect(fileCfg.width == 12uz && fileCfg.height == 8uz && fileCfg.mode == ExecutionMode::MultiThreadSync, "cfg");
    expectEq(fileCfg.sources.size(), 2uz);
    expectEq(fileCfg.sources[1].sx, -1LL);

    const std::string cfgStr = cfgPath.string();
    const AppConfig merged = parseCliArgs(std::array<std::string_view, 9>{
        "lab21var2", "--config", cfgStr, "--mode", "unsync", "--threads", "6", "--source", "5,5,1,9"
    });
    expect(merged.mode == ExecutionMode::MultiThreadUnsync && merged.threadCount == 6uz, "cli override");
    expectEq(merged.sources.size(), 3uz);

    expectThrows<std::invalid_argument>([] {
        (void)parseCliArgs(std::array<std::string_view, 11>{
            "lab21var2", "--width", "10", "--height", "10",
            "--source", "1,1,-2,5", "--matrix-out", "a", "--ppm-out", "b"
        });
    }, "отрицательный радиус");
    expectThrows<std::invalid_argument>([] {
        (void)parseCliArgs(std::array<std::string_view, 11>{
            "lab21var2", "--width", "10", "--height", "10",
            "--threads", "0", "--matrix-out", "a", "--ppm-out", "b"
        });
    }, "threads == 0");
    expectThrows<std::runtime_error>([&dir] { (void)parseConfigFile(dir / "missing.cfg"); }, "missing cfg");

    // Полный цикл HeatmapRunner и проверка обязательных полей лога.
    const AppConfig refCfg = makeReferenceConfig(dir / "ref.txt", dir / "ref.ppm");
    const SynchronizedParallelCalculator calc;
    MemoryLogger logger;
    const RunSummary summary = HeatmapRunner(calc, matrixWriter, ppmWriter, logger).run(refCfg);
    expect(summary.stats.min == 0ULL && summary.stats.max == 13ULL && summary.stats.sum == 117ULL, "runner stats");
    expect(std::filesystem::exists(refCfg.matrixOutputPath) && std::filesystem::exists(refCfg.ppmOutputPath), "files");
    expect(logger.contains("Начало работы программы:"), "лог начала");
    expect(logger.contains("Окончание работы программы:"), "лог окончания");
    expect(logger.contains("Длительность расчёта:"), "лог длительности");
    expect(logger.contains("Промежуточная статистика по потокам:"), "лог потоков");

    std::filesystem::remove_all(dir);
}

} // namespace

int runAllTests() {
    const std::array<std::pair<std::string_view, void (*)()>, 5> tests{{
        { "Domain: формула вклада, clampAxisRange и контроль переполнений", testCheckedMathAndContribution },
        { "Domain: инварианты Heatmap, min/max и точное 128-бит RGB-преобразование", testHeatmapInvariantsAndRgb },
        { "Reference: аналитическое совпадение эталонной матрицы 5x5 в single и sync", testReferenceTaskAcrossModes },
        { "Engine: воспроизводимость single/sync, unsync и проброс overflow_error", testReproducibilityParallelAndOverflow },
        { "IO / CLI / App: матрица, PPM (P6, M==0), конфиг, CLI и HeatmapRunner", testWritersCliAndRunner },
    }};

    std::size_t passed = 0;
    std::size_t failed = 0;
    for (const auto& [name, fn] : tests) {
        try {
            fn();
            ++passed;
            std::cout << "[  OK  ] " << name << '\n';
        } catch (const std::exception& ex) {
            ++failed;
            std::cout << "[ FAIL ] " << name << "\n         " << ex.what() << '\n';
        }
    }

    std::cout << "Итог: пройдено " << passed << " из " << tests.size() << '\n';
    return failed == 0 ? 0 : 1;
}

} // namespace heatmap::tests
