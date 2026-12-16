# Closer for the Flipper Zero

**Closer** is a card game to get to know each other better, on your Flipper Zero.
This is the **Classic** edition: 120 questions in three levels, in English and Dutch.

![Closer on the Flipper Zero](screenshots.png)

Play it in your browser on [davyschroeder.nl/closer.html](https://davyschroeder.nl/closer.html), or put it on your own Flipper.

## How to play

- Sit together with one or more people and pass the Flipper around, or read the cards aloud. Take turns answering.
- The cards come in three levels, shown with hearts at the top of the screen:
  **Light** (40 cards) to break the ice, **Deeper** (50) about memories, dreams and choices, and **Heart** (30) for the honest answers.
- The cards are shuffled per level and dealt from light to heart, so the conversation gets deeper by itself. No card comes twice.
- Pass when you don't want to answer. What is said at the table stays at the table.

| Key | What it does |
|---|---|
| OK or Right | Next card |
| Left | Previous card |
| Back | Menu (your place is kept) |
| Hold Back | Quit |
| Up / Down + OK in the menu | Continue, New game, Language (English / Nederlands) |

The Flipper remembers the language, the shuffled deck and where you were (`apps_data/closer/closer.sav`).

## Install

Download `closer.fap` from the [latest release](https://github.com/davyschroeder/fz_closer/releases/latest) (or `dist/closer.fap` in this repository), copy it with
qFlipper to **SD Card → apps → Games** and start it with **Apps → Games → Closer**.

Or build it yourself with [ufbt](https://github.com/flipperdevices/flipperzero-ufbt):

```
pip install --upgrade ufbt
git clone https://github.com/davyschroeder/fz_closer
cd fz_closer
ufbt launch
```

## Files

| File | What it is |
|---|---|
| `closer.c`, `application.fam`, `closer.png` | The Flipper app |
| `tools/questions.py` | All 120 questions, English and Dutch, with their level |
| `tools/make_data.py` | Makes `src/closer_data.h` and the data block in `web/closer.js` from the questions and the fonts |
| `src/closer_data.h` | Made by `make_data.py`: questions and pixel fonts for the app |
| `web/closer.js` | The browser version, with the same cards, letters and keys |
| `web/index.html` | The browser version as one stand-alone file (works from disk) |
| `tests/render.js` | Draws screens of the browser version without a browser, to check the layout |

To change a question: edit `tools/questions.py` and run `python3 tools/make_data.py`. It checks that every question fits
on the screen (4 lines of 21 characters) and uses plain ASCII.

The letters are the X11 misc-fixed fonts 5x8, 6x10 and 6x13B, which are in the public domain.

## Editions

Classic is the first edition. Others (Couples, Friends, Family, ...) can follow with their own question list.

`dist/closer.fap` is built with ufbt against the Unleashed SDK (unlshd-097); for the official firmware build it yourself with `ufbt`.
