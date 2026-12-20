// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/t9.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    T9State k;
    char q[49] = "";
    t9_reset(&k);
    uint64_t now = 1000000000ull;
    t9_press(&k,q,sizeof q,1,now);
    t9_press(&k,q,sizeof q,1,now+100000000);
    t9_press(&k,q,sizeof q,1,now+200000000);
    assert(!strcmp(q,"c"));
    t9_press(&k,q,sizeof q,1,now+1200000000);
    assert(!strcmp(q,"ca"));
    t9_press(&k,q,sizeof q,2,now+1300000000);
    assert(!strcmp(q,"cad"));
    t9_press(&k,q,sizeof q,3,now+1400000000);
    assert(!strcmp(q,"ca") && k.pending == -1);
    t9_press(&k,q,sizeof q,7,now);
    assert(k.page==T9_UPPER);
    t9_press(&k,q,sizeof q,2,now);
    t9_press(&k,q,sizeof q,2,now+100000000);
    assert(!strcmp(q,"caE"));
    t9_press(&k,q,sizeof q,14,now);
    assert(!strcmp(q,"caE "));
    t9_press(&k,q,sizeof q,13,now);
    assert(k.page==T9_NUMBERS);
    t9_press(&k,q,sizeof q,7,now);
    t9_press(&k,q,sizeof q,7,now+100000000);
    assert(!strcmp(q,"caE 00"));
    t9_press(&k,q,sizeof q,13,now);
    t9_press(&k,q,sizeof q,12,now);
    assert(k.page==T9_SYMBOLS);
    t9_press(&k,q,sizeof q,5,now);
    t9_press(&k,q,sizeof q,5,now+100000000);
    assert(!strcmp(q,"caE 00?"));
    assert(t9_press(&k,q,sizeof q,14,now)==T9_ENTER);
    assert(t9_press(&k,q,sizeof q,19,now)==T9_BACK);
    t9_press(&k,q,sizeof q,18,now);
    assert(!q[0]);
    t9_reset(&k);
    memset(q,'x',47); q[47]=0;
    t9_press(&k,q,sizeof q,1,now);
    assert(strlen(q)==48 && q[47]=='a');
    t9_press(&k,q,sizeof q,1,now+1);
    assert(strlen(q)==48 && q[47]=='b');
    t9_press(&k,q,sizeof q,2,now+2);
    assert(strlen(q)==48 && q[47]=='b');
    t9_press(&k,q,sizeof q,3,now+3);
    assert(strlen(q)==47);
    puts("PASS T9 editing, pages, repeat, timeout, full buffer, search, cancel");
}
