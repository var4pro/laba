module copier.tests;

import std;
import copier;

namespace copier::tests {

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
    void log(std::string_view message) override { lines_.emplace_back(message); }

    [[nodiscard]] bool contains(std::string_view needle) const noexcept {
        return std::ranges::any_of(lines_, [&](const std::string& line) {
            return line.find(needle) != std::string::npos;
        });
    }

private:
    std::vector<std::string> lines_;
};

class SilentLogger final : public ILogger {
public:
    void log(std::string_view) override {}
};

std::filesystem::path makeTempRoot(std::string_view tag) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / ("lab22var2_test_" + std::string(tag));
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root);
    return root;
}

void writePatternFile(const std::filesystem::path& path, std::size_t size, std::uint8_t seed) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::out | std::ios::binary | std::ios::trunc);
    std::vector<char> buf(size);
    for (std::size_t i = 0; i < size; ++i) {
        buf[i] = static_cast<char>((i * 29uz + seed * 13uz) & 0xFFuz);
    }
    if (!buf.empty()) {
        out.write(buf.data(), static_cast<std::streamsize>(buf.size()));
    }
}

void testSelfCopyProhibition() {
    const std::filesystem::path root = makeTempRoot("self_copy");
    const std::filesystem::path src = root / "src";
    std::filesystem::create_directories(src / "sub");

    expect(isSameOrSubpath(src, src), "src == src");
    expect(isSameOrSubpath(src, src / "sub"), "src/sub");
    expect(isSameOrSubpath(src, src / "a" / "b" / "c"), "глубокий потомок");
    expect(isSameOrSubpath(src, root / "other" / ".." / "src" / "sub"), "нормализация ..");
    expect(!isSameOrSubpath(src, root / "src_copy"), "общий строковый префикс не вложен");
    expect(!isSameOrSubpath(src, root / "dst"), "dst вне src");

    expectThrows<std::invalid_argument>([&] { validateNotCopyIntoSelf(src, src); }, "в себя");
    expectThrows<std::invalid_argument>([&] { validateNotCopyIntoSelf(src, src / "nested"); }, "в подкаталог");

    std::filesystem::remove_all(root);
}

void testReferenceTreeSyncAndAsyncReproducibility() {
    const std::filesystem::path root = makeTempRoot("reference_repro");
    const std::filesystem::path src = root / "src";
    prepareReferenceDataset(src);

    std::error_code symEc;
    std::filesystem::create_symlink("non_existent_target.bin", src / "broken_link.lnk", symEc);

    const FilesystemScanner scanner;
    const BlockByteVerifier verifier;
    const TextReportWriter reportWriter;
    SilentLogger silent;

    auto runCase = [&](ExecutionMode mode, std::size_t blockSize, std::size_t concurrency, std::string_view label) {
        AppConfig cfg;
        cfg.mode = mode;
        cfg.sourceDir = src;
        cfg.destDir = root / ("dst_" + std::string(label));
        cfg.blockSize = blockSize;
        cfg.maxConcurrentFiles = concurrency;
        cfg.reportOutputPath = root / ("report_" + std::string(label) + ".txt");
        auto strategy = createCopier(mode);
        return CopierRunner(scanner, *strategy, verifier, reportWriter, silent).run(cfg);
    };

    const CopyReport sync17 = runCase(ExecutionMode::Sync, 17uz, 1uz, "sync_17");
    const CopyReport async17 = runCase(ExecutionMode::Async, 17uz, 4uz, "async_17");
    const CopyReport async4096 = runCase(ExecutionMode::Async, 4096uz, 2uz, "async_4096");

    for (const CopyReport* rep : { &sync17, &async17, &async4096 }) {
        expectEq(rep->totalFilesSucceeded, 5uz);
        expectEq(rep->totalFilesFailed, 0uz);
        expectEq(rep->totalSymlinksSkipped, 2uz);
        expectEq(rep->totalFilesVerified, 5uz);
        expectEq(rep->totalVerificationFailed, 0uz);
        expect(std::filesystem::is_directory(rep->destDir / "nested" / "empty_subdir"), "пустой подкаталог");
        expect(std::filesystem::is_regular_file(rep->destDir / "01_empty.txt")
               && std::filesystem::file_size(rep->destDir / "01_empty.txt") == 0ULL, "0-байтовый файл");
        expect(!std::filesystem::exists(rep->destDir / "broken_link.lnk"), "битый symlink пропущен");
        const bool sawSymlink = std::ranges::any_of(rep->auxiliaryEntries, [](const FileCopyResult& aux) {
            return aux.status == CopyStatus::SkippedSymlink
                && aux.relativePath == (std::filesystem::path("nested") / "link_to_small.lnk");
        });
        expect(sawSymlink, "symlink не разыменован");
    }

    expectEq(sync17.totalBytesCopied, async17.totalBytesCopied);
    expectEq(sync17.totalBytesCopied, async4096.totalBytesCopied);
    for (const FileCopyResult& item : sync17.completedResults) {
        expect(
            verifier.verify(sync17.destDir / item.relativePath, async4096.destDir / item.relativePath, 4096uz).matches,
            "sync и async побайтово совпадают"
        );
    }

    std::filesystem::remove_all(root);
}

void testAsyncConcurrencyAndCompletionOrder() {
    const std::filesystem::path root = makeTempRoot("async_order");
    const std::filesystem::path src = root / "src";

    writePatternFile(src / "00_huge.bin", 4uz * 1024uz * 1024uz, 3);
    for (std::size_t i = 1; i <= 6; ++i) {
        writePatternFile(src / ("0" + std::to_string(i) + "_tiny.bin"), 64uz, static_cast<std::uint8_t>(i));
    }

    AppConfig cfg;
    cfg.mode = ExecutionMode::Async;
    cfg.sourceDir = src;
    cfg.destDir = root / "dst";
    cfg.blockSize = 4096uz;
    cfg.maxConcurrentFiles = 3uz;
    cfg.reportOutputPath = root / "order_report.txt";

    const FilesystemScanner scanner;
    const AsyncDirectoryCopier asyncCopier;
    const BlockByteVerifier verifier;
    const TextReportWriter reportWriter;
    MemoryLogger logger;
    const CopyReport rep = CopierRunner(scanner, asyncCopier, verifier, reportWriter, logger).run(cfg);

    expectEq(rep.totalFilesSucceeded, 7uz);
    expectEq(rep.totalFilesFailed, 0uz);
    expectEq(rep.totalFilesVerified, 7uz);
    expect(rep.peakConcurrentFiles <= cfg.maxConcurrentFiles && rep.peakConcurrentFiles >= 2uz, "лимит параллельности");

    std::size_t hugeCompletion = 0;
    for (std::size_t i = 0; i < rep.completedResults.size(); ++i) {
        const FileCopyResult& item = rep.completedResults[i];
        expectEq(item.completionOrder, i + 1);
        if (item.relativePath == "00_huge.bin") {
            expectEq(item.launchOrder, 1uz);
            hugeCompletion = item.completionOrder;
        }
    }
    expect(hugeCompletion > 1uz, "мелкие файлы завершились раньше крупного");

    expect(logger.contains("Начало работы программы:"), "лог начала");
    expect(logger.contains("Окончание работы программы:"), "лог окончания");
    expect(logger.contains("Длительность:"), "лог длительности");
    expect(logger.contains("Результаты операций копирования (в порядке завершения):"), "лог порядка завершения");
    expect(std::filesystem::exists(cfg.reportOutputPath), "файл отчёта создан");

    std::filesystem::remove_all(root);
}

void testPerFileErrorIsolation() {
    const std::filesystem::path root = makeTempRoot("error_isolation");
    const std::filesystem::path src = root / "src";
    writePatternFile(src / "a_good.bin", 8192uz, 1);
    writePatternFile(src / "b_conflict.bin", 1024uz, 2);
    writePatternFile(src / "c_good.bin", 4096uz, 3);

    const FilesystemScanner scanner;
    const BlockByteVerifier verifier;
    const TextReportWriter reportWriter;
    SilentLogger silent;

    for (const ExecutionMode mode : { ExecutionMode::Sync, ExecutionMode::Async }) {
        const std::filesystem::path dst = root / ("dst_" + toString(mode));
        std::filesystem::create_directories(dst / "b_conflict.bin"); // EISDIR на одном файле

        AppConfig cfg;
        cfg.mode = mode;
        cfg.sourceDir = src;
        cfg.destDir = dst;
        cfg.blockSize = 1024uz;
        cfg.maxConcurrentFiles = 3uz;
        cfg.reportOutputPath = root / ("err_" + toString(mode) + ".txt");

        auto strategy = createCopier(mode);
        const CopyReport rep = CopierRunner(scanner, *strategy, verifier, reportWriter, silent).run(cfg);

        expectEq(rep.totalFilesSucceeded, 2uz);
        expectEq(rep.totalFilesFailed, 1uz);
        expectEq(rep.totalFilesVerified, 2uz);

        bool foundFailed = false;
        for (const FileCopyResult& item : rep.completedResults) {
            if (item.relativePath == "b_conflict.bin") {
                expect(item.status == CopyStatus::Failed && !item.errorMessage.empty(), "ошибка зафиксирована");
                foundFailed = true;
            } else {
                expect(item.status == CopyStatus::Success && item.verified, "остальные файлы скопированы");
            }
        }
        expect(foundFailed, "b_conflict.bin в отчёте");
    }

    std::filesystem::remove_all(root);
}

void testVerifierAndCliValidation() {
    const std::filesystem::path root = makeTempRoot("verify_cli");
    const std::filesystem::path fileA = root / "a.bin";
    const std::filesystem::path fileB = root / "b.bin";
    const std::filesystem::path fileDiff = root / "diff.bin";
    const std::filesystem::path fileShort = root / "short.bin";

    writePatternFile(fileA, 10000uz, 5);
    writePatternFile(fileB, 10000uz, 5);
    writePatternFile(fileDiff, 10000uz, 5);
    writePatternFile(fileShort, 9999uz, 5);

    {
        std::fstream f(fileDiff, std::ios::in | std::ios::out | std::ios::binary);
        f.seekg(5432);
        char ch = 0;
        f.get(ch);
        f.seekp(5432);
        f.put(static_cast<char>(ch ^ 0x01));
    }

    const BlockByteVerifier verifier;
    expect(verifier.verify(fileA, fileB, 1024uz).matches, "идентичные файлы");
    expect(!verifier.verify(fileA, fileDiff, 1024uz).matches, "битый байт обнаружен");
    expect(!verifier.verify(fileA, fileShort, 1024uz).matches, "разный размер обнаружен");
    expect(!verifier.verify(fileA, root / "missing.bin", 1024uz).matches, "отсутствующий файл");

    // Парсинг конфига, CLI-переопределения и валидация ошибок.
    const std::filesystem::path cfgPath = root / "test.cfg";
    {
        std::ofstream out(cfgPath);
        out << "# Конфиг\nmode sync\nsource_dir " << (root / "s").string()
            << "\ndest_dir " << (root / "d").string()
            << "\nblock_size 8192\nmax_concurrent 6\nreport_out " << (root / "rep.txt").string() << '\n';
    }
    const AppConfig fileCfg = parseConfigFile(cfgPath);
    expect(fileCfg.mode == ExecutionMode::Sync && fileCfg.blockSize == 8192uz && fileCfg.maxConcurrentFiles == 6uz,
           "parseConfigFile");

    const std::string cfgStr = cfgPath.string();
    const AppConfig merged = parseCliArgs(std::array<std::string_view, 7>{
        "lab22var2", "--config", cfgStr, "--mode", "async", "--max-concurrent", "12"
    });
    expect(merged.mode == ExecutionMode::Async && merged.maxConcurrentFiles == 12uz, "CLI override");

    const std::string s = (root / "s").string();
    const std::string d = (root / "d").string();
    const std::string sub = (root / "s" / "inner").string();
    expectThrows<std::invalid_argument>([&] {
        (void)parseCliArgs(std::array<std::string_view, 9>{
            "lab22var2", "--source", s, "--dest", d, "--block-size", "0", "--report-out", "r.txt"
        });
    }, "blockSize == 0");
    expectThrows<std::invalid_argument>([&] {
        (void)parseCliArgs(std::array<std::string_view, 9>{
            "lab22var2", "--source", s, "--dest", d, "--max-concurrent", "0", "--report-out", "r.txt"
        });
    }, "maxConcurrent == 0");
    expectThrows<std::invalid_argument>([&] {
        (void)parseCliArgs(std::array<std::string_view, 7>{
            "lab22var2", "--source", s, "--dest", sub, "--report-out", "r.txt"
        });
    }, "self copy in CLI");

    std::filesystem::remove_all(root);
}

} // namespace

int runAllTests() {
    const std::array<std::pair<std::string_view, void (*)()>, 5> tests{{
        { "Domain: запрет копирования каталога внутрь самого себя", testSelfCopyProhibition },
        { "Sync/Async: эталонное дерево (0-байт, пустые папки, symlinks, воспроизводимость)", testReferenceTreeSyncAndAsyncReproducibility },
        { "Async: лимит конкурентных файлов, порядок завершения и логирование", testAsyncConcurrencyAndCompletionOrder },
        { "Error Isolation: ошибка отдельного файла не прерывает остальные (sync/async)", testPerFileErrorIsolation },
        { "Verifier / CLI: побайтовая сверка, парсинг конфига и валидация аргументов", testVerifierAndCliValidation },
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

} // namespace copier::tests
