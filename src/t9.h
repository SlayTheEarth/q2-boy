// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef Q2_BOY_T9_H
#define Q2_BOY_T9_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define T9_DELAY_NS 850000000ull
#define T9_KEY_MAX 20

enum T9Page { T9_LOWER, T9_UPPER, T9_NUMBERS, T9_SYMBOLS };
enum T9Action { T9_INSERT, T9_ERASE, T9_CASE, T9_ENTER, T9_SPACE,
                T9_ABC, T9_123, T9_SYM, T9_CLEAR, T9_BACK };
typedef struct {
    const char *label;
    enum T9Action action;
} T9Key;
typedef struct {
    enum T9Page page;
    int pending;
    unsigned choice;
    uint64_t until;
} T9State;

static void t9_commit(T9State *s) {
    s->pending = -1;
    s->choice = 0;
    s->until = 0;
}
static void t9_reset(T9State *s) {
    s->page = T9_LOWER;
    t9_commit(s);
}

/* Conventional phone keypad groups. Larger character keys retain Pocket Boy's
 * own visual style. The letter, number and symbol pages share common controls. */
static const T9Key t9_letters[] = {
    {".@_-",T9_INSERT},{"abc",T9_INSERT},{"def",T9_INSERT},{"Del",T9_ERASE},
    {"ghi",T9_INSERT},{"jkl",T9_INSERT},{"mno",T9_INSERT},{"ABC",T9_CASE},
    {"pqrs",T9_INSERT},{"tuv",T9_INSERT},{"wxyz",T9_INSERT},{"Search",T9_ENTER},
    {"sym",T9_SYM},{"123",T9_123},{"Space",T9_SPACE}
};
static const T9Key t9_capitals[] = {
    {".@_-",T9_INSERT},{"ABC",T9_INSERT},{"DEF",T9_INSERT},{"Del",T9_ERASE},
    {"GHI",T9_INSERT},{"JKL",T9_INSERT},{"MNO",T9_INSERT},{"abc",T9_CASE},
    {"PQRS",T9_INSERT},{"TUV",T9_INSERT},{"WXYZ",T9_INSERT},{"Search",T9_ENTER},
    {"sym",T9_SYM},{"123",T9_123},{"Space",T9_SPACE}
};
static const T9Key t9_numbers[] = {
    {"1",T9_INSERT},{"2",T9_INSERT},{"3",T9_INSERT},{"Del",T9_ERASE},
    {"4",T9_INSERT},{"5",T9_INSERT},{"6",T9_INSERT},{"0",T9_INSERT},
    {"7",T9_INSERT},{"8",T9_INSERT},{"9",T9_INSERT},{"Search",T9_ENTER},
    {".",T9_INSERT},{"abc",T9_ABC},{"Space",T9_SPACE}
};
static const T9Key t9_symbols[] = {
    {"<=>",T9_INSERT},{"()|",T9_INSERT},{"[]_",T9_INSERT},{"{}~",T9_INSERT},{"Del",T9_ERASE},
    {"!?%",T9_INSERT},{"&*/\\",T9_INSERT},{"#@$",T9_INSERT},{"-+=",T9_INSERT},{".,",T9_INSERT},
    {"^\"",T9_INSERT},{"'`",T9_INSERT},{"+-",T9_INSERT},{":;",T9_INSERT},{"Search",T9_ENTER},
    {"abc",T9_ABC},{"123",T9_123},{"Space",T9_SPACE}
};

static int t9_count(const T9State *s) { return s->page == T9_SYMBOLS ? 18 : 15; }
static T9Key t9_key(const T9State *s, int i) {
    if (i == t9_count(s)) return (T9Key){"Clear",T9_CLEAR};
    if (i == t9_count(s)+1) return (T9Key){"Back",T9_BACK};
    switch (s->page) {
    case T9_UPPER: return t9_capitals[i];
    case T9_NUMBERS: return t9_numbers[i];
    case T9_SYMBOLS: return t9_symbols[i];
    default: return t9_letters[i];
    }
}

// The last visible character is tentative until another key or the timeout.
static enum T9Action t9_press(T9State *s, char *query, size_t cap, int index, uint64_t now) {
    if (index < 0 || index >= t9_count(s)+2) return T9_INSERT;
    T9Key key = t9_key(s,index);
    size_t n = strlen(query);
    if (key.action == T9_INSERT) {
        size_t choices = strlen(key.label);
        if (choices > 1 && s->pending == index && now < s->until && n) {
            s->choice = (s->choice+1) % choices;
            query[n-1] = key.label[s->choice];
            s->until = now + T9_DELAY_NS;
        } else {
            t9_commit(s);
            if (n+1 < cap) {
                query[n++] = key.label[0];
                query[n] = 0;
                if (choices > 1) {
                    s->pending = index;
                    s->until = now + T9_DELAY_NS;
                }
            }
        }
        return key.action;
    }
    t9_commit(s);
    switch (key.action) {
    case T9_ERASE:
        if (n) {
            do { --n; } while (n && ((unsigned char)query[n] & 0xc0) == 0x80);
            query[n] = 0;
        }
        break;
    case T9_CLEAR: query[0] = 0; break;
    case T9_SPACE: if (n+1 < cap) { query[n] = ' '; query[n+1] = 0; } break;
    case T9_CASE: s->page = s->page == T9_LOWER ? T9_UPPER : T9_LOWER; break;
    case T9_ABC: s->page = T9_LOWER; break;
    case T9_123: s->page = T9_NUMBERS; break;
    case T9_SYM: s->page = T9_SYMBOLS; break;
    default: break;
    }
    return key.action;
}
#endif
