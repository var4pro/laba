module copier.cli;

import std;

namespace copier {

namespace {

template <typename IntType>
IntType parseStrictUnsigned(std::string_view token, std::string_view fieldName) {
    if (token.empty()) {
        throw std::invalid_argument("Пустое значение для параметра " + std::string(fieldName));
    }
    IntType value{};
    const char* begin = token.data();
    const char* end = token.data() + token.size();
    const auto [ptr, ec] = std::from_chars(begin, end, value);
    if (ec != std::errc{} || ptr != end) {
        throw std::invalid_argument(
            "Некорректное целое значение '" + std::string(token) + "' для параметра " + std::string(fieldName)
        );
    }
    return value;
}

std::string_view trimView(std::string_view sv) noexcept {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front())) != 0) sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back())) != 0) sv.remove_suffix(1);
    return sv;
}

void writeDeterministicBinaryFile(
    const std::filesystem::path& path,
    std::size_t sizeBytes,
    std::uint8_t seed
) {
    std::ofstream out(path, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("Не удалось создать эталонный файл: " + path.string());
    }
    std::vector<char> data(sizeBytes);
    for (std::size_t i = 0; i < sizeBytes; ++i) {
        data[i] = static_cast<char>((i * 31uz + seed * 17uz) & 0xFFuz);
    }
    if (!data.empty()) {
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
    }
}

void validateRunnableConfig(const AppConfig& config) {
    if (config.sourceDir.empty()) {
        throw std::invalid_argument("Не указан исходный каталог (--source или source_dir в конфиге)");
    }
    if (config.destDir.empty()) {
        throw std::invalid_argument("Не указан целевой каталог (--dest или dest_dir в конфиге)");
    }
    if (config.blockSize == 0) {
        throw std::invalid_argument("Размер блока (--block-size) должен быть >= 1");
    }
    if (config.maxConcurrentFiles == 0) {
        throw std::invalid_argument("Максимальное число одновременных файлов (--max-concurrent) должно быть >= 1");
    }
    if (config.reportOutputPath.empty()) {
        throw std::invalid_argument("Не указан путь к файлу отчёта (--report-out или report_out в конфиге)");
    }
    validateNotCopyIntoSelf(config.sourceDir, config.destDir);
}

} // namespace

AppConfig parseConfigFile(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        throw std::runtime_error("Не удалось открыть конфигурационный файл: " + path.string());
    }

    AppConfig config;
    std::string line;
    std::size_t lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        const std::size_t commentPos = line.find('#');
        const std::string_view view = trimView(
            commentPos == std::string::npos ? std::string_view(line) : std::string_view(line).substr(0, commentPos)
        );
        if (view.empty()) {
            continue;
        }

        std::istringstream iss{ std::string(view) };
        std::string key, val;
        if (!(iss >> key >> val)) {
            throw std::invalid_argument("Некорректная строка конфига #" + std::to_string(lineNo));
        }

        if (key == "mode") {
            config.mode = parseExecutionMode(val);
        } else if (key == "source_dir") {
            config.sourceDir = val;
        } else if (key == "dest_dir") {
            config.destDir = val;
        } else if (key == "block_size") {
            config.blockSize = parseStrictUnsigned<std::size_t>(val, "block_size");
        } else if (key == "max_concurrent") {
            config.maxConcurrentFiles = parseStrictUnsigned<std::size_t>(val, "max_concurrent");
        } else if (key == "report_out") {
            config.reportOutputPath = val;
        } else {
            throw std::invalid_argument(
                "Неизвестный ключ '" + key + "' в конфиге (строка " + std::to_string(lineNo) + ")"
            );
        }
    }

    return config;
}

AppConfig parseCliArgs(std::span<const std::string_view> args) {
    AppConfig config;
    if (args.size() <= 1) {
        config.runTests = true;
        return config;
    }

    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--config") {
            if (i + 1 >= args.size()) {
                throw std::invalid_argument("После --config требуется путь к файлу");
            }
            config = parseConfigFile(std::filesystem::path(args[++i]));
        } else if (args[i] == "--reference") {
            config = makeReferenceConfig(std::filesystem::current_path() / "reference_run");
            config.useReference = true;
        }
    }

    auto requireValue = [&](std::size_t& idx, std::string_view flag) -> std::string_view {
        if (idx + 1 >= args.size()) {
            throw std::invalid_argument("После флага " + std::string(flag) + " требуется значение");
        }
        return args[++idx];
    };

    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string_view arg = args[i];
        if (arg == "--help" || arg == "-h") {
            config.showHelp = true;
            return config;
        }
        if (arg == "--test") {
            config.runTests = true;
            return config;
        }
        if (arg == "--config") {
            ++i;
        } else if (arg == "--reference") {
            config.useReference = true;
        } else if (arg == "--mode") {
            config.mode = parseExecutionMode(requireValue(i, arg));
        } else if (arg == "--source") {
            config.sourceDir = std::filesystem::path(requireValue(i, arg));
        } else if (arg == "--dest") {
            config.destDir = std::filesystem::path(requireValue(i, arg));
        } else if (arg == "--block-size") {
            config.blockSize = parseStrictUnsigned<std::size_t>(requireValue(i, arg), "--block-size");
        } else if (arg == "--max-concurrent") {
            config.maxConcurrentFiles =
                parseStrictUnsigned<std::size_t>(requireValue(i, arg), "--max-concurrent");
        } else if (arg == "--report-out") {
            config.reportOutputPath = std::filesystem::path(requireValue(i, arg));
        } else {
            throw std::invalid_argument("Неизвестный аргумент командной строки: " + std::string(arg));
        }
    }

    validateRunnableConfig(config);
    return config;
}

std::string cliUsageText() {
    return
        "Использование: lab22var2 [опции]\n"
        "  (без аргументов) / --test    Запуск автоматических тестов\n"
        "  --reference                  Подготовить и скопировать эталонное дерево файлов\n"
        "  --config <path>              Загрузка параметров из конфигурационного файла\n"
        "  --mode <sync|async>          Режим копирования (или 1 / 2)\n"
        "  --source <dir>               Путь к исходному каталогу\n"
        "  --dest <dir>                 Путь к целевому каталогу\n"
        "  --block-size <bytes>         Размер блока чтения/записи (>= 1)\n"
        "  --max-concurrent <N>         Максимум одновременно копируемых файлов (>= 1)\n"
        "  --report-out <path>          Путь к файлу отчёта\n"
        "  --help, -h                   Показать эту справку\n";
}

void prepareReferenceDataset(const std::filesystem::path& sourceRoot) {
    std::filesystem::remove_all(sourceRoot);
    std::filesystem::create_directories(sourceRoot / "nested" / "alpha");
    std::filesystem::create_directories(sourceRoot / "nested" / "empty_subdir");

    writeDeterministicBinaryFile(sourceRoot / "00_large_binary.bin", 262144uz, 1);
    writeDeterministicBinaryFile(sourceRoot / "01_empty.txt", 0uz, 0);
    {
        std::ofstream textOut(sourceRoot / "02_small.txt", std::ios::out | std::ios::binary);
        textOut << "Эталонный текстовый файл для проверки копирования и побайтовой сверки.\n";
    }
    writeDeterministicBinaryFile(sourceRoot / "nested" / "alpha" / "data.bin", 32771uz, 7);
    writeDeterministicBinaryFile(sourceRoot / "nested" / "medium.bin", 65539uz, 13);

    std::error_code symEc;
    std::filesystem::create_symlink("../02_small.txt", sourceRoot / "nested" / "link_to_small.lnk", symEc);
}

AppConfig makeReferenceConfig(const std::filesystem::path& workspaceRoot) {
    AppConfig config;
    config.mode = ExecutionMode::Async;
    config.sourceDir = workspaceRoot / "src";
    config.destDir = workspaceRoot / "dst";
    config.blockSize = 4096;
    config.maxConcurrentFiles = 4;
    config.reportOutputPath = workspaceRoot / "reference_report.txt";
    return config;
}

} // namespace copier
