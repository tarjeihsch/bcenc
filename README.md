# bcenc

A small command-line tool that compresses raw RGBA images into BC5 or BC7 GPU texture blocks.

It is built without floating-point contraction, so the same image will compress to the same bytes on Windows and Linux.

## Build

Requires CMake 3.24+ and a C++20 compiler.

```sh
cmake -S . -B build
cmake --build build --config Release
```

## Usage

```sh
bcenc --format bc7 --width 512 --height 512 --mips 1 --input image.rgba --output image.bc7
```

| Option     | Description                                  |
|------------|----------------------------------------------|
| `--format` | `bc5` or `bc7`                               |
| `--width`  | Image width in pixels                        |
| `--height` | Image height in pixels                       |
| `--mips`   | `1` to generate a full mip chain, `0` for none |
| `--input`  | Raw RGBA8 file, exactly `width * height * 4` bytes |
| `--output` | File to write the compressed blocks to       |

All options are required.

## Output

The output is raw block data with no header: 16 bytes per 4×4 block, rows top to bottom.
With `--mips 1`, each mip level follows the previous one, from full size down to 1×1, using a 2×2 box filter.

BC5 encodes the red and green channels, which suits normal maps.

## License

bcenc is released under the MIT license. See [LICENSE](LICENSE).

The encoder comes from [bc7enc_rdo](https://github.com/richgel999/bc7enc_rdo) by Richard Geldreich, Jr., available under MIT or public domain. See [LICENSE-bc7enc_rdo](LICENSE-bc7enc_rdo).
