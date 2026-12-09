# snowva ❄

Terminal snowfall, built the way [cava](https://github.com/karlstav/cava) is built:
C, ncurses, a config at `~/.config/snowva/config`, live config reload.
By default the snow just falls. Set `[audio] enable = 1` and the snow reacts to music
through the same pipeline cava uses:
Pulse/PipeWire or FIFO → FFT (fftw3) → gravity, noise_reduction, autosens, monstercat.

## Build

Dependencies: `ncurses`, `fftw`, `libpulse`.

```sh
make
make install        # to ~/.local/bin, PREFIX=/usr/local for system-wide
```

## Run

```sh
snowva              # config ~/.config/snowva/config, created on first run
snowva -p file      # another config
```

Keys: `↑/↓` more/less snow, `←/→` wind, `+/-` audio sensitivity,
`c` clear drifts, `o` settings, `e` open the config in `$VISUAL`/`$EDITOR` (or `nano`),
`r` reload config, `q` quit.

## Settings

`o` opens a menu on top of the snow with every config option, grouped by section.
Each change shows up at once and is saved to `~/.config/snowva/config`; comments in the file are kept.

`↑↓` select, `←→` change (`Shift` for ×10 steps), `Enter` type a value (hex color, glyphs, source),
`Tab` next section, `d` default value, `e` editor, `o` or `Esc` close.

## Config

Every option with a comment: `example_files/config`.
Main sections: `[snow]` (amount, speed, wind, glyphs), `[drifts]`,
`[color]` (colors, gradient), `[audio]` and `[smoothing]` (sound reaction).

## License

MIT
