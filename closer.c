/* Closer - Classic edition for the Flipper Zero.
   A card game to get to know each other better: 120 questions in three levels (Light, Deeper, Heart),
   in English and Dutch. Cards are shuffled per level and dealt from light to heart.
   Keys: OK or Right = next card, Left = previous card, Back = menu, hold Back = quit.
   The browser version (web/closer.js) shows the same cards with the same letters. */
#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <input/input.h>
#include <storage/storage.h>
#include "src/closer_data.h"

#define SAVE_PATH APP_DATA_PATH("closer.sav")
#define SAVE_MAGIC 0x434C5331u /* "CLS1" */

typedef enum { ScreenTitle, ScreenCard, ScreenEnd } Screen;
typedef enum { LangEn, LangNl } Lang;
typedef enum { ItemPlay, ItemNew, ItemLang } Item;

typedef struct {
    uint32_t magic;
    uint8_t lang;
    uint8_t pos; /* index of the card on screen; CARD_COUNT = finished */
    uint8_t started;
    uint8_t deck[CARD_COUNT];
} Save;

typedef struct {
    Save s;
    Screen screen;
    uint8_t sel;
    FuriMutex* mutex;
} App;

/* ---------- texts ---------- */
static const char* const T_LEVEL[2][3] = {{"LIGHT", "DEEPER", "HEART"}, {"LICHT", "DIEPER", "HART"}};
static const char* const T_PLAY[2] = {"Play", "Spelen"};
static const char* const T_CONT[2] = {"Continue", "Verder"};
static const char* const T_NEW[2] = {"New game", "Nieuw spel"};
static const char* const T_LANG[2] = {"Language: English", "Taal: Nederlands"};
static const char* const T_END1[2] = {"That was the", "Dat was de"};
static const char* const T_END2[2] = {"last card.", "laatste kaart."};
static const char* const T_END3[2] = {"OK = new game", "OK = nieuw spel"};

/* ---------- pixel fonts (X11 misc-fixed, public domain) ---------- */
typedef struct {
    const uint8_t* g;
    uint8_t w, h;
} PixFont;
static const PixFont F_SMALL = {font_small, FONT_SMALL_W, FONT_SMALL_H};
static const PixFont F_TEXT = {font_text, FONT_TEXT_W, FONT_TEXT_H};
static const PixFont F_TITLE = {font_title, FONT_TITLE_W, FONT_TITLE_H};

static void draw_text(Canvas* c, const PixFont* f, int x, int y, const char* t, int scale) {
    for(; *t; t++) {
        unsigned ch = (unsigned char)*t;
        if(ch < 32 || ch > 126) ch = '?';
        const uint8_t* rows = f->g + (ch - 32) * f->h;
        for(int r = 0; r < f->h; r++)
            for(int i = 0; i < f->w; i++)
                if(rows[r] & (0x80 >> i)) {
                    if(scale == 1)
                        canvas_draw_dot(c, x + i, y + r);
                    else
                        canvas_draw_box(c, x + i * scale, y + r * scale, scale, scale);
                }
        x += f->w * scale;
    }
}
static int text_w(const PixFont* f, const char* t, int scale) {
    return (int)strlen(t) * f->w * scale;
}
static void draw_center(Canvas* c, const PixFont* f, int y, const char* t, int scale) {
    draw_text(c, f, (128 - text_w(f, t, scale)) / 2, y, t, scale);
}

/* word wrap into at most 4 lines of 128 / FONT_TEXT_W characters */
#define LINE_CHARS (128 / FONT_TEXT_W)
static int wrap(const char* t, char out[4][LINE_CHARS + 1]) {
    int n = 0, len = 0;
    out[0][0] = 0;
    while(*t) {
        while(*t == ' ') t++;
        const char* w = t;
        while(*t && *t != ' ') t++;
        int wl = t - w;
        if(!wl) break;
        if(len && len + 1 + wl > LINE_CHARS) {
            if(n == 3) break;
            n++;
            len = 0;
            out[n][0] = 0;
        }
        if(len) out[n][len++] = ' ';
        if(wl > LINE_CHARS) wl = LINE_CHARS;
        memcpy(out[n] + len, w, wl);
        len += wl;
        out[n][len] = 0;
    }
    return n + 1;
}

static void draw_heart(Canvas* c, int x, int y, bool full) {
    static const uint8_t H[5] = {0x6C, 0xFE, 0xFE, 0x7C, 0x38}; /* 7 wide */
    static const uint8_t O[5] = {0x6C, 0x92, 0x82, 0x44, 0x38};
    for(int r = 0; r < 5; r++)
        for(int i = 0; i < 7; i++)
            if((full ? H : O)[r] & (0x80 >> i)) canvas_draw_dot(c, x + i, y + r);
    if(full) canvas_draw_dot(c, x + 3, y + 5);
}

/* ---------- deck ---------- */
static void shuffle(uint8_t* a, int n) {
    for(int i = n - 1; i > 0; i--) {
        int j = furi_hal_random_get() % (i + 1);
        uint8_t t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
}
static void new_deck(App* app) {
    int k = 0;
    for(int lvl = 1; lvl <= 3; lvl++) {
        int start = k;
        for(int i = 0; i < CARD_COUNT; i++)
            if(card_level[i] == lvl) app->s.deck[k++] = i;
        shuffle(app->s.deck + start, k - start);
    }
    app->s.pos = 0;
    app->s.started = 0;
}

static void save(App* app) {
    Storage* st = furi_record_open(RECORD_STORAGE);
    File* f = storage_file_alloc(st);
    if(storage_file_open(f, SAVE_PATH, FSAM_WRITE, FSOM_CREATE_ALWAYS)) storage_file_write(f, &app->s, sizeof(Save));
    storage_file_close(f);
    storage_file_free(f);
    furi_record_close(RECORD_STORAGE);
}
static void load(App* app) {
    bool ok = false;
    Storage* st = furi_record_open(RECORD_STORAGE);
    File* f = storage_file_alloc(st);
    if(storage_file_open(f, SAVE_PATH, FSAM_READ, FSOM_OPEN_EXISTING))
        ok = storage_file_read(f, &app->s, sizeof(Save)) == sizeof(Save) && app->s.magic == SAVE_MAGIC &&
             app->s.lang <= LangNl && app->s.pos <= CARD_COUNT;
    storage_file_close(f);
    storage_file_free(f);
    furi_record_close(RECORD_STORAGE);
    if(ok) { /* the deck must hold every card once */
        uint8_t seen[CARD_COUNT] = {0};
        for(int i = 0; i < CARD_COUNT; i++) {
            if(app->s.deck[i] >= CARD_COUNT || seen[app->s.deck[i]]) ok = false;
            else seen[app->s.deck[i]] = 1;
        }
    }
    if(!ok) {
        memset(&app->s, 0, sizeof(Save));
        app->s.magic = SAVE_MAGIC;
        app->s.lang = LangEn;
        new_deck(app);
    }
}

/* ---------- menu ---------- */
static int menu_items(App* app, Item* out) {
    int n = 0;
    out[n++] = ItemPlay;
    if(app->s.started) out[n++] = ItemNew;
    out[n++] = ItemLang;
    return n;
}

/* ---------- drawing ---------- */
static void draw_cb(Canvas* c, void* ctx) {
    App* app = ctx;
    furi_mutex_acquire(app->mutex, FuriWaitForever);
    Lang L = app->s.lang;
    canvas_clear(c);
    canvas_set_color(c, ColorBlack);
    if(app->screen == ScreenTitle) {
        draw_center(c, &F_TITLE, 1, "CLOSER", 2);
        draw_center(c, &F_SMALL, 29, "- Classic -", 1);
        Item it[3];
        int n = menu_items(app, it);
        int y0 = 64 - n * 9;
        for(int i = 0; i < n; i++) {
            char buf[32];
            if(it[i] == ItemPlay) {
                if(app->s.started && app->s.pos < CARD_COUNT)
                    snprintf(buf, sizeof(buf), "%s %d/%d", T_CONT[L], app->s.pos + 1, CARD_COUNT);
                else
                    snprintf(buf, sizeof(buf), "%s", T_PLAY[L]);
            } else if(it[i] == ItemNew)
                snprintf(buf, sizeof(buf), "%s", T_NEW[L]);
            else
                snprintf(buf, sizeof(buf), "%s", T_LANG[L]);
            int y = y0 + i * 9;
            if(i == app->sel) {
                canvas_draw_rbox(c, 6, y, 116, 9, 1);
                canvas_set_color(c, ColorWhite);
            }
            draw_center(c, &F_SMALL, y + 1, buf, 1);
            canvas_set_color(c, ColorBlack);
        }
    } else if(app->screen == ScreenCard) {
        int card = app->s.deck[app->s.pos];
        int lvl = card_level[card];
        draw_text(c, &F_SMALL, 1, 1, T_LEVEL[L][lvl - 1], 1);
        int hx = 2 + text_w(&F_SMALL, T_LEVEL[L][lvl - 1], 1) + 2;
        for(int i = 0; i < 3; i++) draw_heart(c, hx + i * 8, 2, i < lvl);
        char cnt[12];
        snprintf(cnt, sizeof(cnt), "%d/%d", app->s.pos + 1, CARD_COUNT);
        draw_text(c, &F_SMALL, 127 - text_w(&F_SMALL, cnt, 1), 1, cnt, 1);
        canvas_draw_line(c, 0, 10, 127, 10);
        char lines[4][LINE_CHARS + 1];
        int n = wrap(L == LangNl ? card_nl[card] : card_en[card], lines);
        int y = 12 + (52 - n * (FONT_TEXT_H + 1)) / 2;
        for(int i = 0; i < n; i++) draw_center(c, &F_TEXT, y + i * (FONT_TEXT_H + 1), lines[i], 1);
    } else {
        draw_heart(c, 47, 6, true);
        draw_heart(c, 57, 6, true);
        draw_heart(c, 67, 6, true);
        draw_center(c, &F_TEXT, 18, T_END1[L], 1);
        draw_center(c, &F_TEXT, 29, T_END2[L], 1);
        draw_center(c, &F_SMALL, 50, T_END3[L], 1);
    }
    furi_mutex_release(app->mutex);
}

static void input_cb(InputEvent* e, void* ctx) {
    furi_message_queue_put((FuriMessageQueue*)ctx, e, FuriWaitForever);
}

/* returns false to quit */
static bool handle(App* app, InputEvent* e) {
    if(e->key == InputKeyBack && e->type == InputTypeLong) return false;
    if(e->type != InputTypeShort && e->type != InputTypeRepeat) return true;
    if(app->screen == ScreenTitle) {
        Item it[3];
        int n = menu_items(app, it);
        if(app->sel >= n) app->sel = n - 1;
        if(e->key == InputKeyUp) app->sel = (app->sel + n - 1) % n;
        else if(e->key == InputKeyDown) app->sel = (app->sel + 1) % n;
        else if(e->key == InputKeyBack && e->type == InputTypeShort) return false;
        else if(e->key == InputKeyOk || ((e->key == InputKeyLeft || e->key == InputKeyRight) && it[app->sel] == ItemLang)) {
            if(e->type == InputTypeRepeat) return true;
            if(it[app->sel] == ItemPlay) {
                if(app->s.pos >= CARD_COUNT) new_deck(app);
                app->s.started = 1;
                app->screen = ScreenCard;
            } else if(it[app->sel] == ItemNew) {
                new_deck(app);
                app->s.started = 1;
                app->screen = ScreenCard;
            } else {
                app->s.lang = app->s.lang == LangEn ? LangNl : LangEn;
            }
            save(app);
        }
    } else if(app->screen == ScreenCard) {
        if(e->key == InputKeyOk || e->key == InputKeyRight) {
            app->s.pos++;
            if(app->s.pos >= CARD_COUNT) app->screen = ScreenEnd;
            save(app);
        } else if(e->key == InputKeyLeft) {
            if(app->s.pos > 0) app->s.pos--;
        } else if(e->key == InputKeyBack && e->type == InputTypeShort) {
            save(app);
            app->sel = 0;
            app->screen = ScreenTitle;
        }
    } else {
        if(e->key == InputKeyOk && e->type == InputTypeShort) {
            new_deck(app);
            app->s.started = 1;
            app->screen = ScreenCard;
            save(app);
        } else if(e->key == InputKeyLeft) {
            app->s.pos = CARD_COUNT - 1;
            app->screen = ScreenCard;
        } else if(e->key == InputKeyBack && e->type == InputTypeShort) {
            app->sel = 0;
            app->screen = ScreenTitle;
        }
    }
    return true;
}

int32_t closer_app(void* p) {
    UNUSED(p);
    App* app = malloc(sizeof(App));
    memset(app, 0, sizeof(App));
    app->mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    load(app);
    app->screen = ScreenTitle;

    FuriMessageQueue* q = furi_message_queue_alloc(8, sizeof(InputEvent));
    ViewPort* vp = view_port_alloc();
    view_port_draw_callback_set(vp, draw_cb, app);
    view_port_input_callback_set(vp, input_cb, q);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, vp, GuiLayerFullscreen);

    InputEvent e;
    bool run = true;
    while(run) {
        if(furi_message_queue_get(q, &e, FuriWaitForever) == FuriStatusOk) {
            furi_mutex_acquire(app->mutex, FuriWaitForever);
            run = handle(app, &e);
            furi_mutex_release(app->mutex);
            view_port_update(vp);
        }
    }
    save(app);
    view_port_enabled_set(vp, false);
    gui_remove_view_port(gui, vp);
    furi_record_close(RECORD_GUI);
    view_port_free(vp);
    furi_message_queue_free(q);
    furi_mutex_free(app->mutex);
    free(app);
    return 0;
}
