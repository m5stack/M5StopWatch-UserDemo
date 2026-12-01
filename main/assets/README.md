# StopWatch assets

Images use 8-bit [Netpbm PAM](https://netpbm.sourceforge.net/doc/pam.html). RGB files bake to RGB565, with panel byte order on the C152. RGB_ALPHA files bake to premultiplied ARGB8888. GRAYSCALE files supply Alpha8 coverage. The shared build rules generate the headers and the Lucky Wheel pointer atlas. Python 3.8 or newer and its standard library are sufficient.

Fonts are MooncakeUI BitmapFont subsets. The Montserrat headers and fixed text masks come from the Medium and SemiBold TTFs in [Montserrat v7.200](https://github.com/JulietaUla/Montserrat/releases/tag/v7.200). The [SIL Open Font License](fonts/montserrat/OFL.txt) covers the source fonts and the generated Montserrat assets, including the startup logo and About text.

To regenerate the Montserrat headers from the repository root, use a Python environment with Pillow 11.3.0 and uharfbuzz 0.50.2. The reference output uses FreeType 2.13.3 and HarfBuzz 11.2.0.

```sh
python -m pip install Pillow==11.3.0 uharfbuzz==0.50.2
python tools/asset_baker/bake_montserrat.py
```
