module heatmap.cli;

import std;

namespace heatmap {

namespace {

template <typename IntType>
IntType parseStrictInteger(std::string_view token, std::string_view fieldName) {
    if (token.empty()) {
        throw std::invalid_argument("Пустое числовое значение для параметра " + std::string(fieldName));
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

HeatSource parseSourceCsv(std::string_view csv) {
    std::array<std::string_view, 4> parts{};
    std::size_t partIdx = 0;
    std::size_t start = 0;

    while (start <= csv.size()) {
        if (partIdx >= 4) {
            throw std::invalid_argument("Источник должен иметь 4 поля 'sx,sy,R,A': " + std::string(csv));
        }
        const std::size_t comma = csv.find(',', start);
        if (comma == std::string_view::npos) {
            parts[partIdx++] = csv.substr(start);
            break;
        }
        parts[partIdx++] = csv.substr(start, comma - start);
        start = comma + 1;
    }

    if (partIdx != 4) {
        throw std::invalid_argument("Источник должен иметь 4 поля 'sx,sy,R,A': " + std::string(csv));
    }

    return HeatSource{
        .sx = parseStrictInteger<std::int64_t>(parts[0], "sx"),
        .sy = parseStrictInteger<std::int64_t>(parts[1], "sy"),
        .radius = parseStrictInteger<std::uint64_t>(parts[2], "radius"),
        .intensity = parseStrictInteger<std::uint64_t>(parts[3], "intensity")
    };
}

std::string_view trimView(std::string_view sv) noexcept {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front())) != 0) sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back())) != 0) sv.remove_suffix(1);
    return sv;
}

std::size_t defaultThreadCount() noexcept {
    const unsigned hw = std::thread::hardware_concurrency();
    return hw > 0 ? static_cast<std::size_t>(hw) : 4uz;
}

std::string readConfigToken(std::istringstream& iss, std::string_view key, std::size_t lineNumber) {
    std::string val;
    if (!(iss >> val)) {
        throw std::invalid_argument(
            "Отсутствует значение для '" + std::string(key) + "' (строка " + std::to_string(lineNumber) + ")"
        );
    }
    return val;
}

void validateRunnableConfig(const AppConfig& config) {
    if (config.width == 0 || config.height == 0) {
        throw std::invalid_argument("Необходимо указать положительные --width и --height");
    }
    if (config.threadCount == 0) {
        throw std::invalid_argument("Количество потоков (--threads) должно быть >= 1");
    }
    if (config.matrixOutputPath.empty()) {
        throw std::invalid_argument("Не указан путь к файлу числовой матрицы (--matrix-out)");
    }
    if (config.ppmOutputPath.empty()) {
        throw std::invalid_argument("Не указан путь к выходному PPM-изображению (--ppm-out)");
    }
}

} // namespace

AppConfig parseConfigFile(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        throw std::runtime_error("Не удалось открыть конфигурационный файл: " + path.string());
    }

    AppConfig config;
    config.threadCount = defaultThreadCount();

    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(in, line)) {
        ++lineNumber;
        const std::size_t commentPos = line.find('#');
        const std::string_view view = trimView(
            commentPos == std::string::npos ? std::string_view(line) : std::string_view(line).substr(0, commentPos)
        );
        if (view.empty()) {
            continue;
        }

        std::istringstream iss{ std::string(view) };
        std::string key;
        iss >> key;

        if (key == "width") {
            config.width = parseStrictInteger<std::size_t>(readConfigToken(iss, key, lineNumber), "width");
        } else if (key == "height") {
            config.height = parseStrictInteger<std::size_t>(readConfigToken(iss, key, lineNumber), "height");
        } else if (key == "mode") {
            config.mode = parseExecutionMode(readConfigToken(iss, key, lineNumber));
        } else if (key == "threads") {
            config.threadCount = parseStrictInteger<std::size_t>(readConfigToken(iss, key, lineNumber), "threads");
            if (config.threadCount == 0) {
                throw std::invalid_argument("Параметр threads в конфиге должен быть >= 1");
            }
        } else if (key == "matrix_out") {
            config.matrixOutputPath = readConfigToken(iss, key, lineNumber);
        } else if (key == "ppm_out") {
            config.ppmOutputPath = readConfigToken(iss, key, lineNumber);
        } else if (key == "source") {
            std::string sSx, sSy, sR, sA;
            if (!(iss >> sSx >> sSy >> sR >> sA)) {
                throw std::invalid_argument(
                    "Ожидалось 4 числа в строке source (строка " + std::to_string(lineNumber) + ")"
                );
            }
            config.sources.push_back(HeatSource{
                .sx = parseStrictInteger<std::int64_t>(sSx, "sx"),
                .sy = parseStrictInteger<std::int64_t>(sSy, "sy"),
                .radius = parseStrictInteger<std::uint64_t>(sR, "radius"),
                .intensity = parseStrictInteger<std::uint64_t>(sA, "intensity")
            });
        } else {
            throw std::invalid_argument(
                "Неизвестный ключ '" + key + "' в конфиге (строка " + std::to_string(lineNumber) + ")"
            );
        }
    }

    return config;
}

AppConfig parseCliArgs(std::span<const std::string_view> args) {
    AppConfig config;
    config.threadCount = defaultThreadCount();

    if (args.size() <= 1) {
        config.runTests = true;
        return config;
    }

    // Первый проход: базовая конфигурация (--config или --reference), далее переопределяется флагами.
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--config") {
            if (i + 1 >= args.size()) {
                throw std::invalid_argument("После --config требуется путь к файлу");
            }
            config = parseConfigFile(std::filesystem::path(args[++i]));
        } else if (args[i] == "--reference") {
            config = makeReferenceConfig();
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
            // обработан в первом проходе
        } else if (arg == "--mode") {
            config.mode = parseExecutionMode(requireValue(i, arg));
        } else if (arg == "--threads") {
            config.threadCount = parseStrictInteger<std::size_t>(requireValue(i, arg), "--threads");
        } else if (arg == "--width") {
            config.width = parseStrictInteger<std::size_t>(requireValue(i, arg), "--width");
        } else if (arg == "--height") {
            config.height = parseStrictInteger<std::size_t>(requireValue(i, arg), "--height");
        } else if (arg == "--source") {
            config.sources.push_back(parseSourceCsv(requireValue(i, arg)));
        } else if (arg == "--matrix-out") {
            config.matrixOutputPath = std::filesystem::path(requireValue(i, arg));
        } else if (arg == "--ppm-out") {
            config.ppmOutputPath = std::filesystem::path(requireValue(i, arg));
        } else {
            throw std::invalid_argument("Неизвестный аргумент командной строки: " + std::string(arg));
        }
    }

    validateRunnableConfig(config);
    return config;
}

std::string cliUsageText() {
    return
        "Использование: lab21var2 [опции]\n"
        "  (без аргументов) / --test    Запуск автоматических тестов\n"
        "  --reference                  Запуск эталонной задачи 5x5 (3 источника)\n"
        "  --config <path>              Загрузка параметров из конфигурационного файла\n"
        "  --mode <single|unsync|sync>  Режим вычислений (или 1 / 2 / 3)\n"
        "  --threads <N>                Количество вычислительных потоков (N >= 1)\n"
        "  --width <W> --height <H>     Размеры тепловой карты (W > 0, H > 0)\n"
        "  --source <sx,sy,R,A>         Добавить источник (можно указывать многократно)\n"
        "  --matrix-out <path>          Путь для сохранения числовой матрицы\n"
        "  --ppm-out <path>             Путь для сохранения PPM-изображения (P6)\n"
        "  --help, -h                   Показать эту справку\n";
}

AppConfig makeReferenceConfig(
    const std::filesystem::path& matrixOut,
    const std::filesystem::path& ppmOut
) {
    AppConfig config;
    config.mode = ExecutionMode::SingleThread;
    config.threadCount = defaultThreadCount();
    config.width = 5;
    config.height = 5;
    config.sources = {
        HeatSource{ .sx = 1, .sy = 1, .radius = 2, .intensity = 3 },
        HeatSource{ .sx = 3, .sy = 1, .radius = 1, .intensity = 5 },
        HeatSource{ .sx = 2, .sy = 3, .radius = 2, .intensity = 2 }
    };
    config.matrixOutputPath = matrixOut;
    config.ppmOutputPath = ppmOut;
    return config;
}

} // namespace heatmap
