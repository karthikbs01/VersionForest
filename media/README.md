# Demonstration assets

`files-to-forest.gif` is an original concept animation. `terminal-demo.gif`, `terminal-demo.mp4`, `terminal-tree.png`, `terminal-recovery.png`, and `terminal-transcript.txt` use captured stdout from the final application. The replay removes repeated menus and labels the inputs separately. The demo runs in a temporary directory, stages copies of the public sample files with equal modification times, and checks the recovery bytes after the process exits. Timestamps supplied by a normal checkout may change the inferred example.

With Python and Pillow installed, run from the project root:

```sh
python media/generate_demo.py build/VersionForest
python assets/generate_benchmark_chart.py
```

Pass `build/VersionForest.exe` on Windows or the actual executable for your build layout. FFmpeg on `PATH` enables MP4 generation. The C++ application does not need these authoring tools.
