#include "bmp_image.h"
#include "watermark.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <system_error>

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Usage: " << argv[0] << " <original.bmp> <watermark.bmp> <output.bmp>\n";

        return EXIT_FAILURE;
    }

    const std::filesystem::path original_path = argv[1];
    const std::filesystem::path watermark_path = argv[2];
    const std::filesystem::path output_path = argv[3];

    BmpImage original;
    BmpImage mark;

    if (!original.Load(original_path) || !mark.Load(watermark_path)) {
        return EXIT_FAILURE;
    }

    std::error_code error;
    const bool output_exists = std::filesystem::exists(output_path, error);

    if (error) {
        std::cerr << "Error: Cannot check the output path: " << output_path << '\n';

        return EXIT_FAILURE;
    }

    if (output_exists) {
        for (const auto* input_path : {&original_path, &watermark_path}) {
            if (std::filesystem::equivalent(output_path, *input_path, error)) {
                std::cerr << "Error: Output file must be different from both input files\n";

                return EXIT_FAILURE;
            }

            if (error) {
                std::cerr << "Error: Cannot compare file paths\n";

                return EXIT_FAILURE;
            }
        }
    }

    if (!ApplyWatermark(original, mark)) {
        std::cerr << "Error: Original image and watermark must have matching dimensions\n";

        return EXIT_FAILURE;
    }

    if (!original.Save(output_path)) {
        return EXIT_FAILURE;
    }

    std::cout << "Saved watermarked image to " << output_path << '\n';

    return EXIT_SUCCESS;
}
