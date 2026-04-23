/* This Source Code Form is subject to the terms of the Mozilla Public
   License, v. 2.0. If a copy of the MPL was not distributed with this
   file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ARG_CNT 7

enum result_tag {
    Ok = 0,
    Err = 1,
};

typedef struct ParsycResult {
    enum result_tag tag;
    void *value;
    struct {
        char *str;
        size_t len;
    } rest;
} ParsycResult;

typedef struct ParsycFn {
    ParsycResult (*fn)(char *str, size_t len, void *arg[ARG_CNT]);
    void *arg[ARG_CNT];
} ParsycFn;

typedef struct ParsycFnCombine {
    void *(*fn)(void *, void *);
} ParsycFnCombine;

ParsycResult ch(char *str, size_t len, void *arg[ARG_CNT]) {
    char test = *(char *)arg;
    if (len && *str == test) {
        return (ParsycResult){Ok, (void *)(uintptr_t)test, {str + 1, len - 1}};
    } else {
        return (ParsycResult){Err, 0, {str, len}};
    }
}

ParsycFn ch_fn(char test_ch) {
    return (ParsycFn){ch, {(void *)(uintptr_t)test_ch}};
}

ParsycResult str(char *str, size_t len, void *arg[ARG_CNT]) {
    char *test_str = (char *)arg[0];
    size_t test_str_len = (size_t)arg[1];
    if (len >= test_str_len && !memcmp(str, test_str, test_str_len)) {
        return (ParsycResult){
            Ok, (void *)test_str, {str + test_str_len, len - test_str_len}};
    } else {
        return (ParsycResult){Err, 0, {str, len}};
    }
}

ParsycFn str_fn(char *test_str, size_t len) {
    return (ParsycFn){str, {(void *)test_str, (void *)len}};
}

ParsycResult choose(char *str, size_t len, void *arg[ARG_CNT]) {
    ParsycFn *f = arg[0];
    ParsycFn *g = arg[1];

    ParsycResult res = f->fn(str, len, f->arg);
    if (res.tag == Err) {
        return g->fn(str, len, g->arg);
    }

    return res;
}

ParsycFn choose_fn(ParsycFn *f, ParsycFn *g) {
    return (ParsycFn){choose, {(void *)f, (void *)g}};
}

ParsycResult chain(char *str, size_t len, void *arg[ARG_CNT]) {
    ParsycFn *f = arg[0];
    ParsycFn *g = arg[1];

    ParsycResult res = f->fn(str, len, f->arg);
    if (res.tag == Err) {
        return res;
    }

    return g->fn(res.rest.str, res.rest.len, g->arg);
}

ParsycFn chain_fn(ParsycFn *f, ParsycFn *g) {
    return (ParsycFn){chain, {(void *)f, (void *)g}};
}

ParsycResult chain_combine(char *str, size_t len, void *arg[ARG_CNT]) {
    ParsycFn *f = arg[0];
    ParsycFn *g = arg[1];
    void *(*combine)(void *, void *) = arg[2];

    ParsycResult res = f->fn(str, len, f->arg);
    if (res.tag == Err) {
        return res;
    }

    ParsycResult oth_res = g->fn(res.rest.str, res.rest.len, g->arg);
    if (oth_res.tag == Err) {
        return oth_res;
    }

    return (ParsycResult){Ok, combine(res.value, oth_res.value), oth_res.rest};
}

ParsycFn chain_combine_fn(ParsycFn *f, ParsycFn *g,
                          void *(*combine)(void *, void *)) {
    return (ParsycFn){chain_combine, {f, g, combine}};
}

ParsycResult many(char *str, size_t len, void *arg[ARG_CNT]) {
    ParsycFn *f = arg[0];

    ParsycResult oth_res, res = f->fn(str, len, f->arg);
    while (res.tag != Err) {
        oth_res = f->fn(res.rest.str, res.rest.len, f->arg);
        if (oth_res.tag == Err) {
            return res;
        }
        res = oth_res;
    }

    return (ParsycResult){Ok, 0, {str, len}};
}

ParsycFn many_fn(ParsycFn *f) { return (ParsycFn){many, {(void *)f}}; }

ParsycResult some(char *str, size_t len, void *arg[ARG_CNT]) {
    ParsycFn *f = arg[0];

    ParsycResult oth_res, res = f->fn(str, len, f->arg);
    while (res.tag != Err) {
        oth_res = f->fn(res.rest.str, res.rest.len, f->arg);
        if (oth_res.tag == Err) {
            return res;
        }
        res = oth_res;
    }

    return res;
}

ParsycFn some_fn(ParsycFn *f) { return (ParsycFn){some, {(void *)f}}; }

ParsycResult parse(char *str, size_t len, ParsycFn parser) {
    return parser.fn(str, len, parser.arg);
}

void print_parsyc(ParsycResult res) {
    switch (res.tag) {
    case Ok:
        if (res.rest.len > 5) {
            printf("Ok, value = %p, rest = \"%.5s...\":%zu \n", res.value,
                   res.rest.str, res.rest.len);
        } else {
            printf("Ok, value = %p, rest = \"%s\":%zu \n", res.value,
                   res.rest.str, res.rest.len);
        }
        break;
    case Err:
        if (res.rest.len > 5) {
            printf("Err, rest = \"%.5s...\":%zu \n", res.rest.str,
                   res.rest.len);
        } else {
            printf("Err, rest = \"%s\":%zu \n", res.rest.str, res.rest.len);
        }
        break;
    }
}

ParsycResult between_ch(char *str, size_t len, void *arg[ARG_CNT]) {
    char test_l = (char)(uintptr_t)arg[0];
    ParsycFn *f = arg[1];
    char test_r = (char)(uintptr_t)arg[2];

    ParsycFn first = ch_fn(test_l);
    ParsycFn last = ch_fn(test_r);

    ParsycFn chain_0 = chain_fn(&first, f);
    ParsycFn chain_1 = chain_fn(&chain_0, &last);

    return chain_1.fn(str, len, chain_1.arg);
}

ParsycFn between_ch_fn(char test_ch_left, ParsycFn *f, char test_ch_right) {
    return (ParsycFn){between_ch,
                      {(void *)(uintptr_t)test_ch_left, (void *)f,
                       (void *)(uintptr_t)test_ch_right}};
}

/* Currently without space support however
 * a () (a a (a))
 */
ParsycResult recognize_lisp(char *str, size_t len, void *arg[ARG_CNT]) {
    ParsycFn elems;
    ParsycFn sym = ch_fn('a');
    ParsycFn list = between_ch_fn('(', &elems, ')');
    ParsycFn elem = choose_fn(&list, &sym);
    elems = many_fn(&elem);

    return elems.fn(str, len, elems.arg);
}

ParsycFn recognize_lisp_fn() { return (ParsycFn){recognize_lisp, {}}; }

/*
// Combine into a malloced string
void *cs_to_s(void *c0, void *c1) {
    char *s = malloc(3);
    s[0] = (char)(uintptr_t)c0;
    s[1] = (char)(uintptr_t)c1;
    s[2] = 0;
    return s;
}
*/

int main(void) {
    ParsycResult lisp_res = parse("aa()()a(aa(a))a", strlen("aa()()a(aa(a))a"),
                                  recognize_lisp_fn());
    print_parsyc(lisp_res);
    return 0;
}

void test_0(void) {
    ParsycFn ch_a = ch_fn('a');
    ParsycFn ch_b = ch_fn('b');
    ParsycFn str_c = str_fn("cc", 2);
    ParsycFn choose_ab = choose_fn(&ch_a, &ch_b);
    ParsycFn chain_ab = chain_fn(&choose_ab, &choose_ab);
    ParsycFn chain_all = chain_fn(&chain_ab, &str_c);

    print_parsyc(parse("bbcc", 4, choose_ab));
    print_parsyc(parse("abcc", 4, chain_ab));

    ParsycResult bc = parse("abcc", 4, chain_all);
    print_parsyc(bc);
    printf("Resulting String: %s\n", (char *)bc.value);
}
