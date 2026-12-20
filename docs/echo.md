# ECHO and Vitrazh

These offline experiments share tools with the OS. They have separate entry points and test targets.

## ECHO

[The small kernel](../kernel) boots a reversible indexed field. The [lab](../lab) constructs a capsule, a base image and targets. [Studio](../studio) embeds the NEX raster compiler, the ECHO model and generated assets into one HTML file.

From a checkout with the correct SDK selected, run

```sh
make -j1 echo
make -j1 test-boot
make -j1 bundle
```

Open `ECHO.html` locally in a modern browser. The visual boot check compares the entire 320 × 192 guest field at both endpoints. `make boot` launches the ECHO virtual machine. `make signal` uses the prepared scenario. Use `./nexus --demo` for the separate desktop system.

[signal.json](../examples/signal.json) supplies constraints to the composer. [conflict.json](../examples/conflict.json) deliberately requests incompatible values. To create another image, use `node lab/compose.mjs examples/signal.json build/custom`.

The ECHO ZIP includes [its own Makefile](../lab/standalone.mk), the checked SDK, sources, tests, sample capsules and license files. Extract it into an empty directory and run `make -j1 test` from `NEXUS-ECHO/`. The distribution test also verifies that the included compiler can compile `examples/fib.nex` there.

## Vitrazh

Run `make -j1 vitrazh`. Open `build/Vitrazh.html` for the editor or `build/NEXUS-Home.html` for the musical postcard. The editor uses [glass.nex](../examples/glass.nex) for interactive drawing. [haven.nex](../examples/haven.nex) and [homeward.nex](../examples/homeward.nex) supply the sample animation and score. Browser audio may require an explicit user gesture.

The [Vitrazh packer](../vitrazh/pack.mjs) uses a reviewed list of SDK modules and local sources. The UI test exercises drawing, keyboard and touch input, PNG and GIF output, the audio path and exported postcards. See [the developer guide](development.md) for setup.
