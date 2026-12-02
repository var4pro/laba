export module copier.verifier;

import std;

export namespace copier {

struct VerificationResult {
    bool matches = false;
    std::string errorMessage{};
};

// Интерфейс побайтовой проверки совпадения исходного и скопированного файлов (SRP / DIP).
class IFileVerifier {
public:
    virtual ~IFileVerifier() = default;

    [[nodiscard]] virtual VerificationResult verify(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& destPath,
        std::size_t blockSize
    ) const = 0;

protected:
    IFileVerifier() = default;
    IFileVerifier(const IFileVerifier&) = default;
    IFileVerifier(IFileVerifier&&) noexcept = default;
    IFileVerifier& operator=(const IFileVerifier&) = delete;
    IFileVerifier& operator=(IFileVerifier&&) = delete;
};

// Поблочная проверка полного совпадения байтов двух файлов.
class BlockByteVerifier final : public IFileVerifier {
public:
    [[nodiscard]] VerificationResult verify(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& destPath,
        std::size_t blockSize
    ) const override;
};

} // namespace copier
