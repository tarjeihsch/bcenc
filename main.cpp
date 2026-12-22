#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "bc7enc.h"
#include "rgbcx.h"

namespace
{
    struct Mip
    {
        uint32_t width = 0;
        uint32_t height = 0;
        std::vector<uint8_t> pixels;
    };

    Mip Downsample(const Mip& mip)
    {
        Mip next{ std::max(1u, mip.width / 2), std::max(1u, mip.height / 2), {} };
        next.pixels.resize(static_cast<size_t>(next.width) * next.height * 4);

        const auto texel = [&](uint32_t x, uint32_t y, uint32_t channel)
        {
            return static_cast<uint32_t>(mip.pixels[(static_cast<size_t>(std::min(y, mip.height - 1)) * mip.width + std::min(x, mip.width - 1)) * 4 + channel]);
        };

        for (uint32_t y = 0; y < next.height; ++y)
        {
            for (uint32_t x = 0; x < next.width; ++x)
            {
                for (uint32_t channel = 0; channel < 4; ++channel)
                {
                    const uint32_t sum = texel(x * 2, y * 2, channel) + texel(x * 2 + 1, y * 2, channel)
                        + texel(x * 2, y * 2 + 1, channel) + texel(x * 2 + 1, y * 2 + 1, channel);
                    next.pixels[(static_cast<size_t>(y) * next.width + x) * 4 + channel] = static_cast<uint8_t>((sum + 2) / 4);
                }
            }
        }

        return next;
    }

    void Encode(const Mip& mip, bool bc7, const bc7enc_compress_block_params& params, std::vector<uint8_t>& data)
    {
        constexpr size_t BlockSize = 16;
        const uint32_t blocks_x = (mip.width + 3) / 4;
        const uint32_t blocks_y = (mip.height + 3) / 4;
        size_t offset = data.size();
        data.resize(offset + static_cast<size_t>(blocks_x) * blocks_y * BlockSize);

        uint8_t texels[4 * 4 * 4];

        for (uint32_t block_y = 0; block_y < blocks_y; ++block_y)
        {
            for (uint32_t block_x = 0; block_x < blocks_x; ++block_x)
            {
                for (uint32_t y = 0; y < 4; ++y)
                {
                    for (uint32_t x = 0; x < 4; ++x)
                    {
                        const uint32_t sx = std::min(block_x * 4 + x, mip.width - 1);
                        const uint32_t sy = std::min(block_y * 4 + y, mip.height - 1);
                        std::memcpy(texels + (y * 4 + x) * 4, mip.pixels.data() + (static_cast<size_t>(sy) * mip.width + sx) * 4, 4);
                    }
                }

                if (bc7)
                {
                    bc7enc_compress_block(data.data() + offset, texels, &params);
                }
                else
                {
                    rgbcx::encode_bc5(data.data() + offset, texels);
                }

                offset += BlockSize;
            }
        }
    }

    bool ParseU32(std::string_view text, uint32_t& out)
    {
        if (text.empty())
        {
            return false;
        }

        const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), out);
        return ec == std::errc() && ptr == text.data() + text.size();
    }

    int Fail(const char* message)
    {
        std::fprintf(stderr, "bcenc: %s\n", message);
        return 1;
    }
}

int main(int argc, char** argv)
{
    std::string_view format;
    uint32_t width = 0;
    uint32_t height = 0;
    int mips = -1;
    std::string_view input_path;
    std::string_view output_path;

    for (int i = 1; i < argc; ++i)
    {
        const std::string_view flag(argv[i]);

        if (i + 1 >= argc)
        {
            return Fail("missing value for option");
        }

        const std::string_view value(argv[++i]);

        if (flag == "--format")
        {
            format = value;
        }
        else if (flag == "--width")
        {
            if (!ParseU32(value, width))
            {
                return Fail("invalid --width");
            }
        }
        else if (flag == "--height")
        {
            if (!ParseU32(value, height))
            {
                return Fail("invalid --height");
            }
        }
        else if (flag == "--mips")
        {
            if (value == "0")
            {
                mips = 0;
            }
            else if (value == "1")
            {
                mips = 1;
            }
            else
            {
                return Fail("invalid --mips (expected 0 or 1)");
            }
        }
        else if (flag == "--input")
        {
            input_path = value;
        }
        else if (flag == "--output")
        {
            output_path = value;
        }
        else
        {
            return Fail("unknown option");
        }
    }

    if (format != "bc5" && format != "bc7")
    {
        return Fail("invalid --format (expected bc5 or bc7)");
    }

    if (width == 0 || height == 0)
    {
        return Fail("--width and --height must be greater than 0");
    }

    if (mips < 0)
    {
        return Fail("missing --mips (expected 0 or 1)");
    }

    if (input_path.empty() || output_path.empty())
    {
        return Fail("missing --input or --output");
    }

    const uint64_t expected_size = static_cast<uint64_t>(width) * height * 4;
    if (expected_size / 4 / height != width)
    {
        return Fail("image dimensions overflow");
    }

    std::ifstream input(std::filesystem::path(input_path), std::ios::binary | std::ios::ate);
    if (!input.is_open())
    {
        return Fail("cannot open input file");
    }

    const std::streamoff file_size = input.tellg();
    if (file_size < 0 || static_cast<uint64_t>(file_size) != expected_size)
    {
        return Fail("input file size does not match width * height * 4");
    }

    Mip mip{ width, height, std::vector<uint8_t>(static_cast<size_t>(expected_size)) };
    input.seekg(0, std::ios::beg);
    if (!input.read(reinterpret_cast<char*>(mip.pixels.data()), static_cast<std::streamsize>(mip.pixels.size())))
    {
        return Fail("failed to read input file");
    }

    const bool bc7 = format == "bc7";
    bc7enc_compress_block_params params = {};

    if (bc7)
    {
        bc7enc_compress_block_init();
        bc7enc_compress_block_params_init(&params);
        bc7enc_compress_block_params_init_linear_weights(&params);
    }
    else
    {
        rgbcx::init();
    }

    std::vector<uint8_t> output_data;

    for (;;)
    {
        Encode(mip, bc7, params, output_data);

        if (mips == 0 || (mip.width == 1 && mip.height == 1))
        {
            break;
        }

        mip = Downsample(mip);
    }

    std::ofstream output(std::filesystem::path(output_path), std::ios::binary | std::ios::trunc);
    if (!output.is_open()
        || !output.write(reinterpret_cast<const char*>(output_data.data()), static_cast<std::streamsize>(output_data.size()))
        || !output.flush())
    {
        return Fail("failed to write output file");
    }

    return 0;
}
