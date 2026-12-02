export module heatmap.io;

import std;
export import heatmap.domain;

export namespace heatmap {

// Абстрактный контракт сохранения тепловой карты (ISP / OCP / DIP).
class IHeatmapWriter {
public:
    virtual ~IHeatmapWriter() = default;
    virtual void write(const Heatmap& map, const std::filesystem::path& outputPath) const = 0;

protected:
    IHeatmapWriter() = default;
    IHeatmapWriter(const IHeatmapWriter&) = default;
    IHeatmapWriter(IHeatmapWriter&&) noexcept = default;
    IHeatmapWriter& operator=(const IHeatmapWriter&) = delete;
    IHeatmapWriter& operator=(IHeatmapWriter&&) = delete;
};

// Сохранение числовой матрицы интенсивностей в текстовый файл.
class MatrixFileWriter final : public IHeatmapWriter {
public:
    void write(const Heatmap& map, const std::filesystem::path& outputPath) const override;
};

// Сохранение цветной тепловой карты в формате PPM (P6).
class PpmFileWriter final : public IHeatmapWriter {
public:
    void write(const Heatmap& map, const std::filesystem::path& outputPath) const override;
};

} // namespace heatmap
