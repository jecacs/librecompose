// Offline libsndfile probe. Generates synthetic samples and never opens a device.
#include <sndfile.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

namespace {
constexpr int channels = 6;
constexpr int sampleRate = 48000;
constexpr sf_count_t totalFrames = 48000;
constexpr sf_count_t checkpointFrames = 16384;
constexpr std::array<sf_count_t, 7> blocks{64, 127, 256, 511, 1024, 17, 128};

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

int sample24(sf_count_t frame, int channel) {
    // Every value fits PCM24 and has an exact representation as normalized float.
    const auto value = (frame * 257 + channel * 8191) % 16777216;
    return static_cast<int>(value) - 8388608;
}

enum class Finish { close, abrupt, checkpoint };

void writeFile(const std::filesystem::path& path, bool floating, Finish finish) {
    SF_INFO info{};
    info.samplerate = sampleRate;
    info.channels = channels;
    info.format = SF_FORMAT_WAV | (floating ? SF_FORMAT_FLOAT : SF_FORMAT_PCM_24);
    SNDFILE* file = sf_open(path.c_str(), SFM_WRITE, &info);
    require(file != nullptr, sf_strerror(nullptr));
    require(sf_command(file, SFC_SET_UPDATE_HEADER_AUTO, nullptr, SF_FALSE) == SF_FALSE,
            "Could not disable automatic header updates");
    std::vector<int> integers(1024 * channels);
    std::vector<float> floats(1024 * channels);
    sf_count_t position = 0;
    std::size_t block = 0;
    while (position < totalFrames) {
        auto count = std::min(blocks[block++ % blocks.size()], totalFrames - position);
        if (finish == Finish::checkpoint && position < checkpointFrames)
            count = std::min(count, checkpointFrames - position);
        for (sf_count_t frame = 0; frame < count; ++frame) {
            for (int channel = 0; channel < channels; ++channel) {
                const auto index = static_cast<std::size_t>(frame * channels + channel);
                const int value = sample24(position + frame, channel);
                integers[index] = value * 256; // PCM24 occupies the high 24 bits.
                floats[index] = static_cast<float>(value) / 8388608.0f;
            }
        }
        const auto written = floating ? sf_writef_float(file, floats.data(), count)
                                      : sf_writef_int(file, integers.data(), count);
        require(written == count && sf_error(file) == SF_ERR_NO_ERROR,
                "Incomplete audio write");
        position += written;
        if (finish == Finish::checkpoint && position == checkpointFrames) {
            require(sf_command(file, SFC_UPDATE_HEADER_NOW, nullptr, 0) == 0,
                    "Header update failed");
            sf_write_sync(file);
            require(sf_error(file) == SF_ERR_NO_ERROR, "Checkpoint sync failed");
        }
    }
    // Isolate header finalization from outstanding OS writes in both abrupt cases.
    sf_write_sync(file);
    require(sf_error(file) == SF_ERR_NO_ERROR, "Final data sync failed");
    if (finish == Finish::close) {
        require(sf_close(file) == 0, "Close failed");
        return;
    }
    // No sf_close, C++ destructors, or userspace exit handlers run in this child.
    _exit(0);
}

std::uint32_t read32(std::istream& stream) {
    std::array<unsigned char, 4> bytes{};
    stream.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    require(static_cast<bool>(stream), "Truncated WAV chunk");
    return static_cast<std::uint32_t>(bytes[0]) |
           (static_cast<std::uint32_t>(bytes[1]) << 8) |
           (static_cast<std::uint32_t>(bytes[2]) << 16) |
           (static_cast<std::uint32_t>(bytes[3]) << 24);
}

struct Header {
    std::uint32_t declaredBytes;
    std::uint64_t dataOffset;
};

Header findData(std::ifstream& stream) {
    std::array<char, 4> id{};
    stream.read(id.data(), id.size());
    require(std::string(id.data(), 4) == "RIFF", "Expected little-endian RIFF WAV");
    read32(stream);
    stream.read(id.data(), id.size());
    require(std::string(id.data(), 4) == "WAVE", "Expected WAVE");
    while (stream.read(id.data(), id.size())) {
        const auto length = read32(stream);
        if (std::string(id.data(), 4) == "data")
            return {length, static_cast<std::uint64_t>(stream.tellg())};
        stream.seekg(static_cast<std::streamoff>(length) + (length & 1), std::ios::cur);
    }
    throw std::runtime_error("Missing data chunk");
}

void inspect(const std::filesystem::path& path, bool floating, Finish finish) {
    std::ifstream bytes(path, std::ios::binary);
    require(static_cast<bool>(bytes), "Cannot read generated WAV");
    const auto header = findData(bytes);
    const auto frameBytes = channels * (floating ? 4 : 3);
    const auto physicalBytes = std::filesystem::file_size(path) - header.dataOffset;
    require(physicalBytes == static_cast<std::uint64_t>(totalFrames * frameBytes),
            "Physical sample byte count differs");
    const sf_count_t expectedHeader = finish == Finish::close ? totalFrames
                                    : finish == Finish::checkpoint ? checkpointFrames : 0;
    require(header.declaredBytes == expectedHeader * frameBytes,
            "Unexpected declared data length");

    // Validate all sample payload, even when it lies beyond the header's data size.
    for (sf_count_t frame = 0; frame < totalFrames; ++frame) {
        for (int channel = 0; channel < channels; ++channel) {
            const int expected = sample24(frame, channel);
            if (floating) {
                const float value = std::bit_cast<float>(read32(bytes));
                require(value == static_cast<float>(expected) / 8388608.0f,
                        "Physical FLOAT sample differs");
            } else {
                std::array<unsigned char, 3> encoded{};
                bytes.read(reinterpret_cast<char*>(encoded.data()), encoded.size());
                require(static_cast<bool>(bytes), "Truncated PCM24 sample");
                const auto value = static_cast<int>(encoded[0]) |
                                   (static_cast<int>(encoded[1]) << 8) |
                                   (static_cast<int>(encoded[2]) << 16);
                const int signedValue = value >= 8388608 ? value - 16777216 : value;
                require(signedValue == expected, "Physical PCM24 sample differs");
            }
        }
    }

    SF_INFO info{};
    SNDFILE* file = sf_open(path.c_str(), SFM_READ, &info);
    require(file != nullptr, sf_strerror(nullptr));
    require(info.channels == channels && info.samplerate == sampleRate,
            "Reopened channel count or sample rate differs");
    std::vector<int> integers(1024 * channels);
    std::vector<float> floats(1024 * channels);
    sf_count_t position = 0;
    for (;;) {
        const auto count = floating ? sf_readf_float(file, floats.data(), 1024)
                                    : sf_readf_int(file, integers.data(), 1024);
        if (count == 0) break;
        require(position + count <= totalFrames, "Reader returned too many samples");
        for (sf_count_t frame = 0; frame < count; ++frame) {
            for (int channel = 0; channel < channels; ++channel) {
                const auto index = static_cast<std::size_t>(frame * channels + channel);
                const int expected = sample24(position + frame, channel);
                require(floating ? floats[index] == static_cast<float>(expected) / 8388608.0f
                                 : integers[index] == expected * 256,
                        "Decoded sample differs");
            }
        }
        position += count;
    }
    require(sf_error(file) == SF_ERR_NO_ERROR, "Read failed");
    require(sf_close(file) == 0, "Read close failed");
    require(position == info.frames, "Reader frame count differs from SF_INFO");
    if (finish == Finish::close) require(position == totalFrames, "Closed file is incomplete");
    std::cout << path.filename().string() << " written=" << totalFrames
              << " physical=" << physicalBytes / frameBytes
              << " header=" << header.declaredBytes / frameBytes
              << " readable=" << position
              << " physical_samples=exact decoded_samples=exact\n";
}
} // namespace

int main(int argc, char** argv) {
    std::filesystem::path directory;
    try {
        require(argc == 1 || (argc == 2 && std::string(argv[1]) == "--keep"),
                "Usage: recording_probe [--keep]");
        std::array<char, 48> pattern{};
        const std::string prefix = "/tmp/librecompose-recording-probe.XXXXXX";
        std::copy(prefix.begin(), prefix.end(), pattern.begin());
        char* made = mkdtemp(pattern.data());
        require(made != nullptr, "Cannot create temporary directory");
        directory = made;
        std::cout << sf_version_string() << " channels=" << channels
                  << " rate=" << sampleRate << " checkpoint=" << checkpointFrames << '\n';
        std::cout.flush();
        for (bool floating : {false, true}) {
            for (Finish finish : {Finish::close, Finish::abrupt, Finish::checkpoint}) {
                const std::string suffix = finish == Finish::close ? "closed"
                                         : finish == Finish::abrupt ? "abrupt" : "checkpoint";
                const auto path = directory / ((floating ? "float-" : "pcm24-") + suffix + ".wav");
                std::cout.flush();
                const pid_t child = fork();
                require(child >= 0, "fork failed");
                if (child == 0) {
                    try {
                        writeFile(path, floating, finish);
                        _exit(0);
                    } catch (const std::exception& error) {
                        std::cerr << "Writer failed: " << error.what() << '\n';
                        _exit(1);
                    }
                }
                int status = 0;
                require(waitpid(child, &status, 0) == child && WIFEXITED(status) &&
                        WEXITSTATUS(status) == 0, "Writer child failed");
                inspect(path, floating, finish);
            }
        }
        if (argc == 2) std::cout << "Retained generated files in " << directory << '\n';
        else std::filesystem::remove_all(directory);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << " (artifacts retained in " << directory << ")\n";
        return 1;
    }
}
