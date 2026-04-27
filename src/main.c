/* This Source Code Form is subject to the terms of the Mozilla Public
   License, v. 2.0. If a copy of the MPL was not distributed with this
   file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#include "arena.h"
#include <assert.h>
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

ParsycResult ch_fn(char *str, size_t len, void *arg[ARG_CNT]) {
    char test = *(char *)arg;
    if (len && *str == test) {
        return (ParsycResult){Ok, (void *)(uintptr_t)test, {str + 1, len - 1}};
    } else {
        return (ParsycResult){Err, 0, {str, len}};
    }
}

ParsycFn ch(char test_ch) {
    return (ParsycFn){ch_fn, {(void *)(uintptr_t)test_ch}};
}

ParsycResult str_fn(char *str, size_t len, void *arg[ARG_CNT]) {
    char *test_str = (char *)arg[0];
    size_t test_str_len = (size_t)arg[1];
    if (len >= test_str_len && !memcmp(str, test_str, test_str_len)) {
        return (ParsycResult){
            Ok, (void *)test_str, {str + test_str_len, len - test_str_len}};
    } else {
        return (ParsycResult){Err, 0, {str, len}};
    }
}

ParsycFn str(char *test_str, size_t len) {
    return (ParsycFn){str_fn, {(void *)test_str, (void *)len}};
}

ParsycResult choose_fn(char *str, size_t len, void *arg[ARG_CNT]) {
    ParsycFn *f = arg[0];
    ParsycFn *g = arg[1];

    ParsycResult res = f->fn(str, len, f->arg);
    if (res.tag == Err) {
        return g->fn(str, len, g->arg);
    }

    return res;
}

ParsycFn choose(ParsycFn *f, ParsycFn *g) {
    return (ParsycFn){choose_fn, {(void *)f, (void *)g}};
}

ParsycResult chain_fn(char *str, size_t len, void *arg[ARG_CNT]) {
    ParsycFn *f = arg[0];
    ParsycFn *g = arg[1];

    ParsycResult res = f->fn(str, len, f->arg);
    if (res.tag == Err) {
        return res;
    }

    return g->fn(res.rest.str, res.rest.len, g->arg);
}

ParsycFn chain(ParsycFn *f, ParsycFn *g) {
    return (ParsycFn){chain_fn, {(void *)f, (void *)g}};
}

ParsycResult chain_combine_fn(char *str, size_t len, void *arg[ARG_CNT]) {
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

ParsycFn chain_combine(ParsycFn *f, ParsycFn *g,
                       void *(*combine)(void *, void *)) {
    return (ParsycFn){chain_combine_fn, {f, g, combine}};
}

ParsycResult many_fn(char *str, size_t len, void *arg[ARG_CNT]) {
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

ParsycFn many(ParsycFn *f) { return (ParsycFn){many_fn, {(void *)f}}; }

ParsycResult many_acc_fn(char *str, size_t len, void *arg[ARG_CNT]) {
    ParsycFn *f = arg[0];
    void *acc = arg[1];
    void (*fold)(void *, void *) = arg[2];

    ParsycResult oth_res, res = f->fn(str, len, f->arg);
    while (res.tag != Err) {
        fold(acc, res.value);
        oth_res = f->fn(res.rest.str, res.rest.len, f->arg);
        if (oth_res.tag == Err) {
            return (ParsycResult){Ok, acc, res.rest};
        }
        res = oth_res;
    }

    return (ParsycResult){Ok, 0, {str, len}};
}

ParsycFn many_acc(ParsycFn *f, void *acc, void (*fold)(void *, void *)) {
    return (ParsycFn){many_acc_fn, {f, acc, fold}};
}

ParsycResult many_acc_produce_fn(char *str, size_t len, void *arg[ARG_CNT]) {
    ParsycFn *produce = arg[0];
    ParsycFn *f = arg[1];
    void (*fold)(void *, void *) = arg[2];

    ParsycResult acc_res = produce->fn(str, len, produce->arg);
    if (acc_res.tag == Err) {
        return acc_res;
    }

    void *acc = acc_res.value;

    ParsycResult oth_res, res = f->fn(str, len, f->arg);
    if (res.tag == Err) {
        return (ParsycResult){Ok, acc, res.rest};
    }

    while (1) {
        fold(acc, res.value);
        oth_res = f->fn(res.rest.str, res.rest.len, f->arg);
        if (oth_res.tag == Err) {
            return (ParsycResult){Ok, acc, res.rest};
        }
        res = oth_res;
    }
}

ParsycFn many_acc_produce(ParsycFn *produce, ParsycFn *f,
                          void (*fold)(void *, void *)) {
    return (ParsycFn){many_acc_produce_fn, {produce, f, fold}};
}

ParsycResult some_fn(char *str, size_t len, void *arg[ARG_CNT]) {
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

ParsycFn some(ParsycFn *f) { return (ParsycFn){some_fn, {(void *)f}}; }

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

ParsycResult between_ch_fn(char *str, size_t len, void *arg[ARG_CNT]) {
    char test_l = (char)(uintptr_t)arg[0];
    ParsycFn *f = arg[1];
    char test_r = (char)(uintptr_t)arg[2];

    ParsycFn first = ch(test_l);
    ParsycFn last = ch(test_r);
    ParsycFn before = chain(&first, f);

    ParsycResult res = before.fn(str, len, before.arg);
    if (res.tag == Err) {
        return res;
    }

    ParsycResult oth_res = last.fn(res.rest.str, res.rest.len, last.arg);

    if (oth_res.tag == Err) {
        return res;
    }

    return (ParsycResult){Ok, res.value, oth_res.rest};
}

ParsycFn between_ch(char test_ch_left, ParsycFn *f, char test_ch_right) {
    return (ParsycFn){
        between_ch_fn,
        {(void *)(uintptr_t)test_ch_left, f, (void *)(uintptr_t)test_ch_right}};
}

ParsycResult map_fn(char *str, size_t len, void *arg[ARG_CNT]) {
    Arena **arena = arg[0];
    ParsycFn *f = arg[1];
    void (*tform)(Arena **arena, void *) = arg[2];

    ParsycResult res = f->fn(str, len, f->arg);
    if (res.tag == Ok) {
        tform(arena, &res.value);
    }
    return res;
}

ParsycFn map(Arena **arena, ParsycFn *f, void (*tform)(Arena **arena, void *)) {
    return (ParsycFn){map_fn, {arena, f, tform}};
}

// LISP
enum lisp_type {
    LispInvalid = 0,
    LispList,
    LispChar,
};

typedef struct LispObj {
    struct LispObj *next;
    enum lisp_type type;
    union {
        struct LispObj *list;
        char c;
    };
} LispObj;

void map_sym(Arena **arena, void *sym) {
    void **ref_value = sym;
    LispObj *obj = alloc(arena, *obj);
    obj->type = LispChar;
    obj->c = *(char *)ref_value;
    *ref_value = obj;
}

ParsycResult list_produce_fn(char *str, size_t len, void *arg[ARG_CNT]) {
    Arena **arena = arg[0];

    LispObj *list = alloc(arena, *list);
    list->type = LispList;

    return (ParsycResult){Ok, list, {str, len}};
}

ParsycFn list_produce(Arena **arena) {
    return (ParsycFn){list_produce_fn, {arena}};
}

void fold_elems(void *acc, void *a) {
    LispObj *list = acc;
    if (!list->list) {
        list->list = a;
        return;
    }

    LispObj *iter = list->list;
    while (iter->next) {
        iter = iter->next;
    }
    iter->next = a;
}

ParsycResult lisp_fn(char *str, size_t len, void *arg[ARG_CNT]) {
    Arena **arena = arg[0];
    ParsycFn producer = list_produce(arena);

    ParsycFn sym = ch('a');
    ParsycFn obj_sym = map(arena, &sym, map_sym);

    ParsycFn elems;
    ParsycFn list = between_ch('(', &elems, ')');
    ParsycFn elem = choose(&list, &obj_sym);
    elems = many_acc_produce(&producer, &elem, fold_elems);

    return elems.fn(str, len, elems.arg);
}

ParsycFn lisp(Arena **arena) { return (ParsycFn){lisp_fn, {arena}}; }

void print_lisp_list(LispObj *value, size_t offset) {
    while (value) {
        switch (value->type) {
        case LispInvalid:
            printf("%*cInvalid\n", (int)offset, ' ');
            break;
        case LispList:
            printf("%*cList:\n", (int)offset, ' ');
            print_lisp_list(value->list, offset + 2);
            break;
        case LispChar:
            printf("%*cChar %c\n", (int)offset, ' ', value->c);
            break;
        }
        value = value->next;
    }
}

int main(void) {
    char space[4096] = {0};
    Arena *arena = create_from(space, sizeof(space), sizeof(space));

    ParsycResult lisp_res =
        parse("(aa()()a(aa(a))a)", strlen("(aa()()a(aa(a))a)"), lisp(&arena));
    print_parsyc(lisp_res);
    print_lisp_list(lisp_res.value, 0);
    return 0;
}

void test_0(void) {
    ParsycFn ch_a = ch('a');
    ParsycFn ch_b = ch('b');
    ParsycFn str_c = str("cc", 2);
    ParsycFn choose_ab = choose(&ch_a, &ch_b);
    ParsycFn chain_ab = chain(&choose_ab, &choose_ab);
    ParsycFn chain_all = chain(&chain_ab, &str_c);

    print_parsyc(parse("bbcc", 4, choose_ab));
    print_parsyc(parse("abcc", 4, chain_ab));

    ParsycResult bc = parse("abcc", 4, chain_all);
    print_parsyc(bc);
    printf("Resulting String: %s\n", (char *)bc.value);
}
