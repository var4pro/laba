module copier.verifier;

import std;

namespace copier {

VerificationResult BlockByteVerifier::verify(
    const std::filesystem::path& sourcePath,
    const std::filesystem::path& destPath,
    std::size_t blockSize
) const {
    auto fail = [](std::string msg) {
        return VerificationResult{ .matches = false, .errorMessage = std::move(msg) };
    };

    if (blockSize == 0) {
        return fail("Размер блока для проверки должен быть положительным");
    }

    std::error_code srcEc, dstEc;
    const std::uintmax_t srcSize = std::filesystem::file_size(sourcePath, srcEc);
    if (srcEc) {
        return fail("Не удалось получить размер исходного файла: " + srcEc.message());
    }
    const std::uintmax_t dstSize = std::filesystem::file_size(destPath, dstEc);
    if (dstEc) {
        return fail("Не удалось получить размер целевого файла: " + dstEc.message());
    }
    if (srcSize != dstSize) {
        return fail(std::format("Размеры файлов не совпадают: исходный {} Б, целевой {} Б", srcSize, dstSize));
    }
    if (srcSize == 0) {
        return VerificationResult{ .matches = true };
    }

    std::ifstream srcIn(sourcePath, std::ios::in | std::ios::binary);
    if (!srcIn.is_open()) {
        return fail("Не удалось открыть исходный файл для верификации");
    }
    std::ifstream dstIn(destPath, std::ios::in | std::ios::binary);
    if (!dstIn.is_open()) {
        return fail("Не удалось открыть целевой файл для верификации");
    }

    std::vector<char> srcBuf(blockSize);
    std::vector<char> dstBuf(blockSize);
    std::uint64_t offset = 0;

    while (srcIn && dstIn) {
        srcIn.read(srcBuf.data(), static_cast<std::streamsize>(srcBuf.size()));
        dstIn.read(dstBuf.data(), static_cast<std::streamsize>(dstBuf.size()));

        const std::streamsize srcRead = srcIn.gcount();
        const std::streamsize dstRead = dstIn.gcount();
        if (srcRead != dstRead) {
            return fail("Разный размер прочитанных блоков при верификации");
        }
        if (srcRead > 0) {
            const auto count = static_cast<std::size_t>(srcRead);
            if (!std::ranges::equal(std::span<const char>(srcBuf.data(), count),
                                    std::span<const char>(dstBuf.data(), count))) {
                return fail(std::format("Несовпадение байтов начиная со смещения {} Б", offset));
            }
            offset += count;
        }
        if (srcIn.bad() || dstIn.bad()) {
            return fail("Ошибка чтения при побайтовой верификации");
        }
    }

    return VerificationResult{ .matches = true };
}

} // namespace copier
