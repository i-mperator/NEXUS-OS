# Writing NEX inside NEXUS OS

The guest compiler reads source files from Home and standard modules from ROM. It generates an executable for the NEXUS loader. A Linux raster ELF has a different runtime interface.

## Compile a program from Home

Start a fresh demo session and enter the following in the guest terminal. Run one command at a time.

```text
build fib.nex 10
run fib.elf 12
```

The compiler creates `fib.elf`. The first call returns 55. The next command reuses the saved program and returns 144. With no numeric argument, `build fib.nex` only builds the program.

## Select a value

Try the following at the guest prompt. Input `12` has both bits in the mask set. Input `8` has just one.

```text
write mask.nex fn run(n:u32)->u32 {return (n & 0b0000_1100)==0x0c ? 1 : 0;}
build mask.nex 12
run mask.elf 8
```

The results are `1` and `0`. A single underscore can separate digits in decimal, binary or hexadecimal numbers. The compiler checks both alternatives of `condition ? yes : no`. At runtime it evaluates only the selected alternative. Use a boolean condition and either two booleans or two compatible integers.

## Match an integer

`match` compares one integer with up to 16 constant labels and evaluates the single selected result. Include the final `_` fallback. Try these commands in the terminal.

```text
write sides.nex fn run(n:u32)->u32 {return match(n){1=>3,2=>4,3=>6,_=>0};}
build sides.nex 2
run sides.elf 4
```

The first call returns 4 and the second returns 0. [Compass](https://github.com/i-mperator/NEX/blob/main/examples/compass.nex) uses `match` with direction constants from `@input.nex`. The [language guide](https://github.com/i-mperator/NEX/blob/main/docs/NEX.md#match-expressions) covers label and result types.

## Count bytes with an array

Try the [built-in histogram](OS.md#inspect-a-document) first to see the graph. To experiment with the source in a built OS checkout, start a temporary Home with the [histogram filter](https://github.com/i-mperator/NEX/blob/main/examples/histogram.nex) from the locked SDK.

```sh
bash nexus --try build/sdk/examples/histogram.nex --serial --silent
```

At the guest prompt, run one command at a time.

```text
write sample.txt BANANA
filter draft.nex sample.txt counts.bin
ls
```

The launcher names the imported source `draft.nex`. The filter produces 512 bytes, one little-endian `u16` counter per possible input byte. The counter for `A` starts at byte 130 and holds 3. Use `off` when finished. To inspect the binary result on the host, follow the [SDK example](https://github.com/i-mperator/NEX/blob/main/docs/sdk.md).

The array `bins:[u16;256]` lives inside a packed record. `countof(Histogram,bins)` returns 256. Indices run from 0 to 255. NEXC rejects an invalid literal index at build time. For a computed index it emits an unsigned check before the access. An out-of-range index stops the task with fault 6. A failed filter does not commit its output.

The full record must fit the current buffer. Filters have 8,192 bytes for each buffer. A `draw` program has 20,480 bytes including its frame, with 4,096 bytes of persistent state starting at offset 16,384. See the [language reference](https://github.com/i-mperator/NEX/blob/main/docs/NEX.md#fixed-size-array-fields).

## Import a standard module

Save the following UTF-8 text in Notes as `root.nex`. The program can also be created from the guest prompt with `write root.nex use "@math.nex"; fn run(n:u32)->u32 { return isqrt(n); }`.

```nex
use "@math.nex";

fn run(n:u32)->u32 {
    return isqrt(n);
}
```

Run `build root.nex 1764`. The expected output is `result = 42`. Run `run root.elf 1763` to obtain 41. The same fixture runs on the host using WebAssembly.

| Import | Use |
|---|---|
| `@math.nex` | Integer square roots, signed coordinates and trigonometric helpers. |
| `@canvas.nex` | Clear a canvas, draw rectangles and pixels, and set palette entries. |
| `@shapes.nex` | Lines, filled discs and rings. |
| `@digits.nex` | Numeric labels on a canvas. |
| `@input.nex` | Decode held keys and pointer fields. |
| `@notes.nex` | Read note levels, step positions and key mappings. |

`use "helpers.nex";` resolves another file on Home. The `@` prefix selects ROM. Imported libraries can only import other libraries. Keep names to 23 characters including the extension and optional prefix. A project may use at most eight dependencies, each up to 8,192 bytes. Home imposes the same file-size limit on the entry source and the finished guest executable. Save edits before compiling. Cycles, missing modules, type errors and unsupported program profiles produce diagnostics.

Use `filter list` to see text filters. Try `demo harp` on a graphical session with sound enabled. Enter `off` to shut down. Changes in a demo session are temporary.
