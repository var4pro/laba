import std;
import heatmap;
import heatmap.tests;

int main(int argc, char* argv[]) {
    try {
        std::vector<std::string_view> args;
        args.reserve(static_cast<std::size_t>(argc));
        for (int i = 0; i < argc; ++i) {
            args.emplace_back(argv[i]);
        }

        const heatmap::AppConfig config = heatmap::parseCliArgs(args);
        if (config.showHelp) {
            std::cout << heatmap::cliUsageText();
            return 0;
        }
        if (config.runTests) {
            return heatmap::tests::runAllTests();
        }

        heatmap::ConsoleLogger logger(std::cout);
        auto calculator = heatmap::createCalculator(config.mode);
        const heatmap::MatrixFileWriter matrixWriter;
        const heatmap::PpmFileWriter ppmWriter;
        const heatmap::HeatmapRunner runner(*calculator, matrixWriter, ppmWriter, logger);
        (void)runner.run(config);
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Ошибка: " << ex.what() << '\n';
        return 1;
    }
}
