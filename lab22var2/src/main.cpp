import std;
import copier;
import copier.tests;

int main(int argc, char* argv[]) {
    try {
        std::vector<std::string_view> args;
        args.reserve(static_cast<std::size_t>(argc));
        for (int i = 0; i < argc; ++i) {
            args.emplace_back(argv[i]);
        }

        const copier::AppConfig config = copier::parseCliArgs(args);
        if (config.showHelp) {
            std::cout << copier::cliUsageText();
            return 0;
        }
        if (config.runTests) {
            return copier::tests::runAllTests();
        }
        if (config.useReference) {
            copier::prepareReferenceDataset(config.sourceDir);
        }

        copier::ConsoleLogger logger(std::cout);
        const copier::FilesystemScanner scanner;
        auto strategy = copier::createCopier(config.mode);
        const copier::BlockByteVerifier verifier;
        const copier::TextReportWriter reportWriter;

        const copier::CopierRunner runner(scanner, *strategy, verifier, reportWriter, logger);
        (void)runner.run(config);
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Ошибка: " << ex.what() << '\n';
        return 1;
    }
}
