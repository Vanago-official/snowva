# snowva ❄

Снігопад у терміналі, зроблений за зразком [cava](https://github.com/karlstav/cava):
C, ncurses, конфіг у `~/.config/snowva/config`, живе перезавантаження конфігу.
За замовчуванням сніг просто падає. Якщо в конфігу ввімкнути `[audio] enable = 1`,
сніг реагує на музику через той самий конвеєр, що в cava:
Pulse/PipeWire або FIFO → FFT (fftw3) → gravity, noise_reduction, autosens, monstercat.

## Збірка

Залежності: `ncurses`, `fftw`, `libpulse`.

```sh
make
make install        # у ~/.local/bin, PREFIX=/usr/local для системи
```

## Запуск

```sh
snowva              # конфіг ~/.config/snowva/config, створюється при першому запуску
snowva -p file      # інший конфіг
```

Клавіші: `↑/↓` більше/менше снігу, `←/→` вітер, `+/-` чутливість до звуку,
`c` прибрати кучугури, `o` відкрити конфіг у `$VISUAL`/`$EDITOR` (або `nano`),
`r` перечитати конфіг, `q` вийти.

## Конфіг

Усі параметри з поясненнями: `example_files/config`.
Головні секції: `[snow]` (кількість, швидкість, вітер, гліфи), `[drifts]` (кучугури),
`[color]` (кольори, градієнт), `[audio]` і `[smoothing]` (реакція на звук).

## Ліцензія

MIT
