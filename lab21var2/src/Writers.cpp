module heatmap.io;

import std;

namespace heatmap {

namespace {

void ensureParentDirectory(const std::filesystem::path& outputPath) {
    const std::filesystem::path parent = outputPath.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent);
    }
}

} // namespace

void MatrixFileWriter::write(const Heatmap& map, const std::filesystem::path& outputPath) const {
    if (outputPath.empty()) {
        throw std::invalid_argument("Путь для сохранения числовой матрицы не может быть пустым");
    }
    ensureParentDirectory(outputPath);

    std::ofstream out(outputPath, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("Не удалось открыть файл матрицы для записи: " + outputPath.string());
    }

    const std::size_t width = map.width();
    const std::size_t height = map.height();
    const std::span<const std::uint64_t> cells = map.data();

    std::string lineBuffer;
    lineBuffer.reserve(width * 8uz);
    for (std::size_t y = 0; y < height; ++y) {
        lineBuffer.clear();
        const std::size_t rowOffset = y * width;
        for (std::size_t x = 0; x < width; ++x) {
            if (x > 0) {
                lineBuffer.push_back(' ');
            }
            lineBuffer.append(std::to_string(cells[rowOffset + x]));
        }
        lineBuffer.push_back('\n');
        out.write(lineBuffer.data(), static_cast<std::streamsize>(lineBuffer.size()));
    }

    if (!out) {
        throw std::runtime_error("Ошибка при записи числовой матрицы в файл: " + outputPath.string());
    }
}

void PpmFileWriter::write(const Heatmap& map, const std::filesystem::path& outputPath) const {
    if (outputPath.empty()) {
        throw std::invalid_argument("Путь для сохранения PPM-изображения не может быть пустым");
    }
    ensureParentDirectory(outputPath);

    std::ofstream out(outputPath, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("Не удалось открыть PPM-файл для записи: " + outputPath.string());
    }

    const std::string header =
        "P6\n" + std::to_string(map.width()) + " " + std::to_string(map.height()) + "\n255\n";
    out.write(header.data(), static_cast<std::streamsize>(header.size()));

    const std::uint64_t maxVal = map.maxIntensity();
    const std::span<const std::uint64_t> cells = map.data();
    std::vector<char> pixels(cells.size() * 3uz);
    for (std::size_t i = 0; i < cells.size(); ++i) {
        const RgbColor color = intensityToRgb(cells[i], maxVal);
        pixels[i * 3uz] = static_cast<char>(color.r);
        pixels[i * 3uz + 1uz] = static_cast<char>(color.g);
        pixels[i * 3uz + 2uz] = static_cast<char>(color.b);
    }
    out.write(pixels.data(), static_cast<std::streamsize>(pixels.size()));

    if (!out) {
        throw std::runtime_error("Ошибка записи PPM-изображения: " + outputPath.string());
    }
}

} // namespace heatmap
