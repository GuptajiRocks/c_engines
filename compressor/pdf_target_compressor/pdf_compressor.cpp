#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

struct Candidate {
    fs::path path;
    std::uintmax_t bytes = 0;
    int dpi = 0;
    int quality = 0;
    bool lossless = false;
};

#ifdef _WIN32
#error "This starter implementation currently targets Linux/macOS shells. Windows support can be added with CreateProcess."
#endif

static std::string shellQuote(const std::string& s) {
    // POSIX single-quote escaping.
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
}

static bool runCommand(const std::string& command) {
    const int rc = std::system(command.c_str());
    return rc == 0;
}

static std::uintmax_t fileSize(const fs::path& p) {
    std::error_code ec;
    auto n = fs::file_size(p, ec);
    return ec ? 0 : n;
}

static std::string humanSize(std::uintmax_t bytes) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2);
    if (bytes >= 1024ULL * 1024ULL)
        out << (static_cast<double>(bytes) / (1024.0 * 1024.0)) << " MiB";
    else
        out << (static_cast<double>(bytes) / 1024.0) << " KiB";
    return out.str();
}

static bool isPdf(const fs::path& p) {
    return fs::exists(p) && fs::is_regular_file(p) &&
           p.extension() == ".pdf" && fileSize(p) > 0;
}

static std::uintmax_t parseTarget(const std::string& input) {
    std::string s;
    for (char c : input)
        if (!std::isspace(static_cast<unsigned char>(c)))
            s += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    std::size_t pos = 0;
    double value = std::stod(s, &pos);
    std::string unit = s.substr(pos);
    double multiplier = 1.0;

    if (unit.empty() || unit == "b") multiplier = 1.0;
    else if (unit == "kb") multiplier = 1000.0;
    else if (unit == "kib") multiplier = 1024.0;
    else if (unit == "mb") multiplier = 1000.0 * 1000.0;
    else if (unit == "mib") multiplier = 1024.0 * 1024.0;
    else if (unit == "gb") multiplier = 1000.0 * 1000.0 * 1000.0;
    else if (unit == "gib") multiplier = 1024.0 * 1024.0 * 1024.0;
    else throw std::runtime_error("Unknown target-size unit: " + unit);

    if (!std::isfinite(value) || value <= 0)
        throw std::runtime_error("Target size must be a positive number.");

    return static_cast<std::uintmax_t>(std::llround(value * multiplier));
}

static void printUsage(const char* exe) {
    std::cout
        << "PDF Target Compressor (C++17)\n\n"
        << "Usage:\n  " << exe << " <input.pdf> <target-size> [output.pdf]\n\n"
        << "Examples:\n"
        << "  " << exe << " report.pdf 2MB\n"
        << "  " << exe << " report.pdf 750KB smaller.pdf\n\n"
        << "Units: B, KB, KiB, MB, MiB, GB, GiB\n";
}

int main(int argc, char* argv[]) {
    if (argc < 3 || argc > 4) {
        printUsage(argv[0]);
        return 1;
    }

    try {
        const fs::path input = fs::absolute(argv[1]);
        if (!isPdf(input)) {
            std::cerr << "Error: input must be an existing, non-empty .pdf file.\n";
            return 1;
        }

        const std::uintmax_t target = parseTarget(argv[2]);
        fs::path output;
        if (argc == 4) {
            output = fs::absolute(argv[3]);
        } else {
            output = input.parent_path() /
                (input.stem().string() + "_compressed.pdf");
        }

        if (input == output) {
            std::cerr << "Error: output path must differ from input path.\n";
            return 1;
        }

        fs::create_directories(output.parent_path());
        const auto originalBytes = fileSize(input);

        const auto stamp = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const fs::path work = fs::temp_directory_path() /
            ("pdf_target_compressor_" + std::to_string(stamp));
        fs::create_directories(work);

        std::vector<Candidate> candidates;
        auto addCandidate = [&](const fs::path& p, int dpi, int quality,
                                bool lossless) {
            const auto bytes = fileSize(p);
            if (bytes > 0)
                candidates.push_back({p, bytes, dpi, quality, lossless});
        };

        std::cout << "Input:  " << input << " (" << humanSize(originalBytes) << ")\n";
        std::cout << "Target: " << humanSize(target) << "\n\n";

        // Keep the original as a candidate. This matters if it is already
        // closer to the requested size than any transformed version.
        const fs::path originalCandidate = work / "original.pdf";
        fs::copy_file(input, originalCandidate, fs::copy_options::overwrite_existing);
        addCandidate(originalCandidate, 0, 0, true);

        // Pass 1: QPDF structural optimization (lossless).
        const fs::path qpdfOut = work / "lossless.pdf";
        const std::string qpdfCmd =
            "qpdf --stream-data=compress --object-streams=generate " +
            shellQuote(input.string()) + " " + shellQuote(qpdfOut.string());
        std::cout << "[1/2] Trying lossless QPDF optimization...\n";
        if (runCommand(qpdfCmd) && isPdf(qpdfOut)) {
            addCandidate(qpdfOut, 0, 0, true);
            std::cout << "      Result: " << humanSize(fileSize(qpdfOut)) << "\n";
        } else {
            std::cout << "      QPDF pass failed; continuing with original PDF.\n";
        }

        // If lossless optimization already hits the target exactly, no lossy
        // pass is needed.
        auto bestIt = std::min_element(candidates.begin(), candidates.end(),
            [&](const Candidate& a, const Candidate& b) {
                return std::llabs(static_cast<long long>(a.bytes) -
                                   static_cast<long long>(target)) <
                       std::llabs(static_cast<long long>(b.bytes) -
                                   static_cast<long long>(target));
            });

        if (bestIt == candidates.end() || bestIt->bytes != target) {
            std::cout << "\n[2/2] Searching lossy settings with Ghostscript...\n";

            // Higher settings are tried first. All candidates are retained
            // until the best size/quality trade-off is selected.
            const std::vector<int> dpis = {300, 240, 200, 180, 150, 120, 96, 72};
            const std::vector<int> qualities = {95, 90, 85, 80, 75, 70, 60, 50, 40};

            int attempt = 0;
            for (int dpi : dpis) {
                for (int quality : qualities) {
                    ++attempt;
                    const fs::path candidate = work /
                        ("gs_" + std::to_string(dpi) + "_" +
                         std::to_string(quality) + ".pdf");

                    std::ostringstream cmd;
                    cmd << "gs -q -dNOPAUSE -dBATCH -dSAFER "
                        << "-sDEVICE=pdfwrite -dCompatibilityLevel=1.5 "
                        << "-dDetectDuplicateImages=true "
                        << "-dCompressFonts=true -dSubsetFonts=true "
                        << "-dAutoRotatePages=/None "
                        << "-dDownsampleColorImages=true "
                        << "-dColorImageDownsampleType=/Bicubic "
                        << "-dColorImageResolution=" << dpi << " "
                        << "-dColorImageDownsampleThreshold=1.0 "
                        << "-dAutoFilterColorImages=false "
                        << "-dColorImageFilter=/DCTEncode "
                        << "-dJPEGQ=" << quality << " "
                        << "-dDownsampleGrayImages=true "
                        << "-dGrayImageDownsampleType=/Bicubic "
                        << "-dGrayImageResolution=" << dpi << " "
                        << "-dGrayImageDownsampleThreshold=1.0 "
                        << "-dAutoFilterGrayImages=false "
                        << "-dGrayImageFilter=/DCTEncode "
                        << "-dDownsampleMonoImages=true "
                        << "-dMonoImageDownsampleType=/Subsample "
                        << "-dMonoImageResolution=" << std::max(72, dpi) << " "
                        << "-sOutputFile=" << shellQuote(candidate.string()) << " "
                        << shellQuote(input.string());

                    if (runCommand(cmd.str()) && isPdf(candidate)) {
                        addCandidate(candidate, dpi, quality, false);
                        std::cout << "  Try " << std::setw(2) << attempt
                                  << ": " << dpi << " DPI, JPEG Q"
                                  << quality << " -> "
                                  << humanSize(fileSize(candidate)) << "\n";
                    }
                }
            }
        }

        if (candidates.empty()) {
            std::cerr << "Error: no valid PDF candidate was produced.\n";
            fs::remove_all(work);
            return 2;
        }

        // Primary objective: minimum absolute distance from target.
        // Tie-break: prefer lossless, then higher DPI, then higher JPEG quality.
        auto score = [&](const Candidate& c) {
            const long double distance = std::fabs(
                static_cast<long double>(c.bytes) -
                static_cast<long double>(target));
            return distance;
        };

        const Candidate* best = &candidates.front();
        for (const auto& c : candidates) {
            const auto d = score(c);
            const auto bd = score(*best);
            if (d < bd ||
                (d == bd && c.lossless && !best->lossless) ||
                (d == bd && c.lossless == best->lossless && c.dpi > best->dpi) ||
                (d == bd && c.lossless == best->lossless &&
                 c.dpi == best->dpi && c.quality > best->quality)) {
                best = &c;
            }
        }

        // Copy through a temporary sibling, then rename to avoid leaving a
        // partially written output if the copy fails.
        const fs::path staged = output.string() + ".tmp";
        fs::copy_file(best->path, staged, fs::copy_options::overwrite_existing);
        if (fs::exists(output)) fs::remove(output);
        fs::rename(staged, output);

        const auto finalBytes = fileSize(output);
        const double reduction = originalBytes == 0 ? 0.0 :
            (1.0 - static_cast<double>(finalBytes) /
             static_cast<double>(originalBytes)) * 100.0;

        std::cout << "\n========== RESULT ==========\n"
                  << "Output:       " << output << "\n"
                  << "Original:     " << humanSize(originalBytes) << "\n"
                  << "Final:        " << humanSize(finalBytes) << "\n"
                  << "Target:       " << humanSize(target) << "\n"
                  << "Difference:   " << humanSize(
                         finalBytes > target ? finalBytes - target
                                             : target - finalBytes) << "\n"
                  << "Size change:  " << std::fixed << std::setprecision(2)
                  << reduction << "%\n"
                  << "Method:       "
                  << (best->lossless ? "lossless" :
                      ("Ghostscript, " + std::to_string(best->dpi) +
                       " DPI, JPEG Q" + std::to_string(best->quality)))
                  << "\n";

        if (finalBytes > target)
            std::cout << "Note: target could not be reached; this is the closest "
                         "candidate found and is still larger than requested.\n";
        else if (finalBytes < target)
            std::cout << "Note: output is below target; the program does not add "
                         "padding to inflate the PDF.\n";

        fs::remove_all(work);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
