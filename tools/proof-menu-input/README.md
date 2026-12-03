# Menu input and duck-call proof

After configuring the project (which applies the runtime patches), build and run:

```
c++ -std=c++20 -I lib/RecompFrontend/recompui/src/base -I include \
  tools/proof-menu-input/menu_input_proof.cpp -o menu-input-proof
./menu-input-proof
```

This checks both signed stick releases, hysteresis, suppression across menu transitions,
and finite, bounded, audible quack PCM with silent endpoints. An optional output filename
writes the original call as 48000 Hz mono float32 for listening or conversion with FFmpeg.
It does not test a physical controller or the renderer's confirmation flow.
