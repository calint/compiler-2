// 'roome/src/*.baz' ported to C++ function by function, to compare the code
// baz generates with that of a C++ compiler: the same data layout and system
// calls, no standard library, 'Int' is the 'int' of baz
//
// the output is the same as that of 'roome', port a change of it here too.
// the memory routines are in 'mem.cpp'. the sector commands use the file
// 'sdcard' in the current directory.
//
// build and check, from this directory ('-O2' or another level):
//   FLAGS="-std=c++23 -O2 -ffreestanding -fno-exceptions -fno-rtti
//     -fno-stack-protector -fno-pie -no-pie -nostdlib -static
//     -fno-asynchronous-unwind-tables -fno-tree-loop-distribute-patterns"
//   g++ $FLAGS roome.cpp mem.cpp -o /tmp/roome-x86_64
//   riscv64-elf-g++ -march=rv32i -mabi=ilp32 $FLAGS roome.cpp mem.cpp -lgcc \
//     -o /tmp/roome-rv32i
//   IN=$PWD/../../roome/qa; cd /tmp; truncate -s 1M sdcard
//   ./roome-x86_64 <$IN/roome.in | cmp - $IN/roome.out
//   qemu-riscv32 roome-rv32i <$IN/roome.in | cmp - $IN/roome.out
//
// clang++ for x86_64: '-fno-builtin' instead of the last flag
#include <stddef.h>
#include <stdint.h>
#ifdef __x86_64__
using Int = int64_t;
static long sys(long n, long a, long b = 0, long c = 0, long d = 0,
                long e = 0) {
    register long r10 asm("r10") = d;
    register long r8 asm("r8") = e;
    long r;
    asm volatile("syscall"
                 : "=a"(r)
                 : "a"(n), "D"(a), "S"(b), "d"(c), "r"(r10), "r"(r8)
                 : "rcx", "r11", "memory");
    return r;
}
enum {
    SYS_read = 0,
    SYS_write = 1,
    SYS_close = 3,
    SYS_exit = 60,
    SYS_openat = 257
};
static long seek(long fd, Int pos) { return sys(8, fd, pos, 0); }
#else
using Int = int32_t;
static long sys(long n, long a, long b = 0, long c = 0, long d = 0,
                long e = 0) {
    register long a7 asm("a7") = n;
    register long a0 asm("a0") = a;
    register long a1 asm("a1") = b;
    register long a2 asm("a2") = c;
    register long a3 asm("a3") = d;
    register long a4 asm("a4") = e;
    asm volatile("ecall"
                 : "+r"(a0)
                 : "r"(a7), "r"(a1), "r"(a2), "r"(a3), "r"(a4)
                 : "memory");
    return a0;
}
enum {
    SYS_openat = 56,
    SYS_close = 57,
    SYS_read = 63,
    SYS_write = 64,
    SYS_exit = 93
};
static long seek(long fd, Int pos) {
    int64_t r;
    return sys(62, fd, 0, pos, long(&r), 0);
}
#endif

extern "C" {
void* memcpy(void* __restrict d, const void* __restrict s, size_t n);
void* memset(void* d, int c, size_t n);
int memcmp(const void* a, const void* b, size_t n);
void* memmove(void* d, const void* s, size_t n);
}

[[noreturn]] static void exit_(Int code) {
    sys(SYS_exit, code);
    __builtin_unreachable();
}
static void check(Int code, bool ok) {
    if (!ok)
        exit_(code);
}

static const char str_nl[] = "\n", str_comma[] = ", ", str_back[] = "\b",
                  str_space[] = " ";

struct printer {
    bool silenced;
    void set_silenced(bool v) { silenced = v; }
    void print_at(const char* s, Int count, Int start) const {
        if (silenced)
            return;
        sys(SYS_write, 1, long(s + start), count);
    }
    void print(const char* s, Int count) const { print_at(s, count, 0); }
    template <size_t N> void print_all(const char (&s)[N]) const {
        print(s, N - 1);
    }
    void println() const { print_all(str_nl); }
};
static printer out;

template <class T> static bool equal(const T& a, const T& b) {
    return memcmp(&a, &b, sizeof(T)) == 0;
}
static bool equal(Int a, Int b) { return a == b; }

template <class T, Int capacity> struct list {
    T array[capacity];
    Int len;
    bool is_full() const { return len == capacity; }
    Int reserve() { return len++; }
    void push(const T& item) {
        Int ix = reserve();
        array[ix] = item;
    }
    void insert_at(Int pos, T item) {
        Int i = len;
        while (i != pos) {
            array[i] = array[i - 1];
            --i;
        }
        array[pos] = item;
        ++len;
    }
    void delete_index(Int ix) {
        memmove(&array[ix], &array[ix + 1], size_t(len - ix - 1) * sizeof(T));
        --len;
    }
    Int index_of(const T& item) const {
        for (Int i = 0; i < len; ++i)
            if (equal(array[i], item))
                return i;
        return len;
    }
    Int find_or_add(const T& item) {
        Int res = index_of(item);
        if (res != len)
            return res;
        res = reserve();
        array[res] = item;
        return res;
    }
    void delete_item(const T& item) {
        Int ix = index_of(item);
        if (ix == len)
            return;
        delete_index(ix);
    }
    template <class L> void append(const L& src) {
        memcpy(&array[len], src.array, size_t(src.len) * sizeof(T));
        len += src.len;
    }
};

enum { act_insert, act_backspace, act_delete, act_left, act_right, act_ignore };

static long read_byte(char& c) { return sys(SYS_read, 0, long(&c), 1); }

static Int input_escape_action() {
    Int res = act_ignore;
    char c;
    if (read_byte(c) == 0)
        return res;
    if (c != '[')
        return res;
    Int first = 0;
    for (;;) {
        if (read_byte(c) == 0)
            return res;
        if (first == 0)
            first = c;
        if (c >= '@')
            break;
    }
    if (c == 'D')
        res = act_left;
    if (c == 'C')
        res = act_right;
    if (first == '3' && c == '~')
        res = act_delete;
    return res;
}

template <Int capacity> struct text : list<char, capacity> {
    void print() const { out.print(this->array, this->len); }
    template <size_t N> void add(const char (&s)[N]) {
        memcpy(&this->array[this->len], s, N - 1);
        this->len += N - 1;
    }
    void redraw_from(Int pos, Int blanks) const {
        Int back = this->len - pos;
        if (back > 0)
            out.print_at(this->array, back, pos);
        if (blanks == 1) {
            out.print_all(str_space);
            ++back;
        }
        while (back != 0) {
            out.print_all(str_back);
            --back;
        }
    }
    bool input() {
        char c;
        Int pos = 0;
        this->len = 0;
        for (;;) {
            if (read_byte(c) == 0)
                return false;
            Int act = act_insert;
            if (c == '\x7f' || c == '\b')
                act = act_backspace;
            if (c == '\x1b')
                act = input_escape_action();
            if (act == act_ignore)
                continue;
            if (act == act_backspace) {
                if (pos > 0) {
                    --pos;
                    this->delete_index(pos);
                    out.print_all(str_back);
                    redraw_from(pos, 1);
                }
                continue;
            }
            if (act == act_delete) {
                if (pos < this->len) {
                    this->delete_index(pos);
                    redraw_from(pos, 1);
                }
                continue;
            }
            if (act == act_left) {
                if (pos > 0) {
                    --pos;
                    out.print_all(str_back);
                }
                continue;
            }
            if (act == act_right) {
                if (pos < this->len) {
                    out.print_at(this->array, 1, pos);
                    ++pos;
                }
                continue;
            }
            if (c == '\n') {
                out.print(&c, 1);
                break;
            }
            if (this->is_full())
                continue;
            out.print(&c, 1);
            this->insert_at(pos, c);
            ++pos;
            redraw_from(pos, 0);
        }
        return true;
    }
};

struct joiner {
    bool printed;
    template <size_t N> void next(const char (&lead)[N]) {
        if (printed) {
            out.print_all(str_comma);
            return;
        }
        out.print_all(lead);
        printed = true;
    }
};

struct tokenizer {
    text<1024> string;
    Int start, end;
    void reset() {
        start = 0;
        end = 0;
    }
    bool input() {
        reset();
        return string.input();
    }
    void set_line(const char* script, Int line_start, Int count) {
        reset();
        memcpy(string.array, script + line_start, size_t(count));
        string.len = count;
    }
    void skip_whitespace() {
        start = end;
        for (;;) {
            if (start >= string.len) {
                end = start;
                return;
            }
            if (string.array[start] != ' ')
                break;
            ++start;
        }
        end = start;
    }
    void next() {
        skip_whitespace();
        end = start;
        for (;;) {
            if (end >= string.len)
                break;
            if (string.array[end] == ' ')
                break;
            ++end;
        }
    }
    Int len() const { return end - start; }
    void print() const { out.print_at(string.array, len(), start); }
    template <size_t N> bool is_array(const char (&s)[N]) const {
        return len() == Int(N - 1) &&
               memcmp(s, &string.array[start], N - 1) == 0;
    }
    template <class T> bool is(const T& s) const {
        return len() == s.len &&
               memcmp(s.array, &string.array[start], size_t(s.len)) == 0;
    }
    bool is_empty() const { return start == end; }
    template <class T> T token() const {
        T res;
        res.len = len();
        if (res.len > Int(sizeof res.array))
            res.len = sizeof res.array;
        memset(res.array, 0, sizeof res.array);
        memcpy(res.array, &string.array[start], size_t(res.len));
        return res;
    }
    void to_end() {
        skip_whitespace();
        end = string.len;
    }
    template <size_t N> bool next_or_say(const char (&msg)[N]) {
        next();
        bool res = !is_empty();
        if (!res)
            out.print_all(msg);
        return res;
    }
    bool to_int(Int& value) const {
        if (is_empty() || len() > 9)
            return false;
        value = 0;
        for (Int ix = start; ix != end; ++ix) {
            char c = string.array[ix];
            if (c < '0' || c > '9')
                return false;
            value = value * 10 + c - '0';
        }
        return true;
    }
    template <size_t N> bool next_name_or_say(const char (&question)[N]);
    bool next_sector_or_say(Int& sector);
};

static const char str_uc[] = "u c ", str_exits[] = "exits: ";
using id_list = list<Int, 128>;
using name = text<32>;
using note = text<128>;
using description = text<512>;
using message_text = text<512>;
static const char str_told_u[] = " told u ", str_said[] = " said ";
enum { message_told, message_said, message_event };
struct message {
    Int from, kind;
    message_text txt;
    void print() const;
};
struct messages : list<message, 8> {
    void add(Int from, Int kind, const message_text& t) {
        Int ix = reserve();
        array[ix].from = from;
        array[ix].kind = kind;
        array[ix].txt = t;
    }
};
struct entity {
    name nm;
    Int room_id;
    id_list objects;
    messages msgs;
    void print_messages() {
        for (Int i = 0; i < msgs.len; ++i) {
            msgs.array[i].print();
            out.println();
        }
        msgs.len = 0;
    }
    Int find_object(const tokenizer& tz) const;
};
struct entities_t {
    entity array[32];
    Int len;
    bool is_full() const { return len == 32; }
    Int add(const name& nm, Int room_id) {
        Int id = len++;
        entity& e = array[id];
        memset(&e, 0, sizeof e);
        e.nm = nm;
        e.room_id = room_id;
        return id;
    }
};
static entities_t entities = {{{{{{'u'}, 1}}, 0, {}, {}}}, 1};
void message::print() const {
    entities.array[from].nm.print();
    if (kind == message_said)
        out.print_all(str_said);
    else if (kind == message_told)
        out.print_all(str_told_u);
    else if (kind == message_event)
        out.print_all(str_space);
    txt.print();
}
static list<name, 128> link_names;
struct link {
    Int link_name_id, to;
};
struct links_t : list<link, 16> {
    void add(Int id, Int to) {
        Int ix = reserve();
        array[ix] = {id, to};
    }
    Int find(const tokenizer& tz) const {
        for (Int i = 0; i < len; ++i)
            if (tz.is(link_names.array[array[i].link_name_id]))
                return i;
        return len;
    }
    Int index_of_link_to(Int room_id) const {
        for (Int i = 0; i < len; ++i)
            if (array[i].to == room_id)
                return i;
        return len;
    }
};
struct object {
    name nm;
};
struct objects_t : list<object, 1024> {
    Int add(const name& nm) {
        Int id = reserve();
        array[id].nm = nm;
        return id;
    }
};
static objects_t objects;
static const char str_u_r_in[] = "u r in ";
struct room {
    name nm;
    description desc;
    note nt;
    id_list ents;
    links_t links;
    id_list objs;
    void print(Int cur_entity) const {
        if (nm.len != 0) {
            out.print_all(str_u_r_in);
            nm.print();
            out.println();
        }
        if (desc.len != 0) {
            desc.print();
            out.println();
        }
        joiner present{};
        for (Int i = 0; i < ents.len; ++i) {
            Int e = ents.array[i];
            if (e == cur_entity)
                continue;
            present.next(str_uc);
            entities.array[e].nm.print();
        }
        for (Int i = 0; i < objs.len; ++i) {
            present.next(str_uc);
            objects.array[objs.array[i]].nm.print();
        }
        if (present.printed)
            out.println();
        if (links.len != 0) {
            out.print_all(str_exits);
            for (Int i = 0; i < links.len; ++i) {
                if (i != 0)
                    out.print_all(str_comma);
                link_names.array[links.array[i].link_name_id].print();
            }
            out.println();
        }
        if (nt.len != 0) {
            nt.print();
            out.println();
        }
    }
};
struct rooms_t {
    room array[128];
    Int len;
    bool is_full() const { return len == 128; }
    Int reserve() { return len++; }
};
static rooms_t rooms = {{{{}, {}, {}, {{0}, 1}, {}, {}}}, 1};

Int entity::find_object(const tokenizer& tz) const {
    for (Int i = 0; i < objects.len; ++i)
        if (tz.is(::objects.array[objects.array[i]].nm))
            return i;
    return objects.len;
}

static const char str_not_understood[] = "not understood\n";
static void notify_room(Int room_id, Int from, Int kind,
                        const message_text& t) {
    const id_list& es = rooms.array[room_id].ents;
    for (Int i = 0, n = es.len; i < n; ++i) {
        Int e = es.array[i];
        if (e == from)
            continue;
        if (entities.array[e].msgs.is_full())
            continue;
        entities.array[e].msgs.add(from, kind, t);
    }
}
static const char str_went_to[] = "went to ", str_go_where[] = "go where\n",
                  str_no_such_exit[] = "cannot go there\n", str_home[] = "home",
                  str_arrived_from[] = "arrived from ";
static void action_go(Int eid, tokenizer& tz) {
    if (!tz.next_or_say(str_go_where))
        return;
    if (tz.is_array(str_home))
        exit_(0);
    Int cur = entities.array[eid].room_id;
    Int found = rooms.array[cur].links.find(tz);
    if (found == rooms.array[cur].links.len) {
        out.print_all(str_no_such_exit);
        return;
    }
    link l = rooms.array[cur].links.array[found];
    Int to = l.to;
    entities.array[eid].room_id = to;
    rooms.array[to].ents.push(eid);
    rooms.array[cur].ents.delete_item(eid);
    out.print_all(str_went_to);
    tz.print();
    out.println();
    message_text went;
    went.len = 0;
    memset(went.array, 0, sizeof went.array);
    went.add(str_went_to);
    went.append(link_names.array[l.link_name_id]);
    notify_room(cur, eid, message_event, went);
    Int back = rooms.array[to].links.index_of_link_to(cur);
    check(2, back != rooms.array[to].links.len);
    message_text arrived;
    arrived.len = 0;
    memset(arrived.array, 0, sizeof arrived.array);
    arrived.add(str_arrived_from);
    arrived.append(
        link_names.array[rooms.array[to].links.array[back].link_name_id]);
    notify_room(to, eid, message_event, arrived);
}
static const char str_what_name[] = "what name\n",
                  str_name_too_long[] = "name too long\n",
                  str_new_room_name[] = "new room name\n";
template <size_t N>
bool tokenizer::next_name_or_say(const char (&question)[N]) {
    if (!next_or_say(question))
        return false;
    if (len() > 32) {
        out.print_all(str_name_too_long);
        return false;
    }
    return true;
}
static const char str_what_exit_name_to[] = "what is exit name to new room\n",
                  str_what_exit_name_back[] =
                      "what is exit name back to this room\n",
                  str_new_room_created[] = "new room created\n",
                  str_no_room_for_room[] = "no room for another room or exit\n";
static void action_new_room(Int eid, tokenizer& tz) {
    if (!tz.next_name_or_say(str_what_exit_name_to))
        return;
    Int cur = entities.array[eid].room_id;
    if (rooms.is_full() || rooms.array[cur].links.is_full() ||
        link_names.len + 2 > 128) {
        out.print_all(str_no_room_for_room);
        return;
    }
    name to = tz.token<name>();
    if (!tz.next_name_or_say(str_what_exit_name_back))
        return;
    name back = tz.token<name>();
    Int id = link_names.find_or_add(to), back_id = link_names.find_or_add(back);
    Int r = rooms.reserve();
    rooms.array[cur].links.add(id, r);
    rooms.array[r].links.add(back_id, cur);
    out.print_all(str_new_room_created);
}
static const char str_new_room_description[] = "new room description\n",
                  str_new_room_note[] = "new room note\n";
static void action_set_room_description(Int eid, tokenizer& tz) {
    tz.to_end();
    rooms.array[entities.array[eid].room_id].desc = tz.token<description>();
    out.print_all(str_new_room_description);
}
static void action_set_room_note(Int eid, tokenizer& tz) {
    tz.to_end();
    rooms.array[entities.array[eid].room_id].nt = tz.token<note>();
    out.print_all(str_new_room_note);
}
static void action_set_room_name(Int eid, tokenizer& tz) {
    if (!tz.next_name_or_say(str_what_name))
        return;
    rooms.array[entities.array[eid].room_id].nm = tz.token<name>();
    out.print_all(str_new_room_name);
}
static const char str_new_entity_created[] = "new entity created\n",
                  str_no_room_for_entity[] = "no room for another entity\n";
static void action_new_entity(Int eid, tokenizer& tz) {
    if (!tz.next_name_or_say(str_what_name))
        return;
    name nm = tz.token<name>();
    Int room_id = entities.array[eid].room_id;
    if (entities.is_full()) {
        out.print_all(str_no_room_for_entity);
        return;
    }
    Int id = entities.add(nm, room_id);
    rooms.array[room_id].ents.push(id);
    out.print_all(str_new_entity_created);
}
static const char str_new_object_created[] = "new object created\n",
                  str_no_room_for_object[] = "no room for another object\n";
static void action_new_object(Int eid, tokenizer& tz) {
    if (!tz.next_name_or_say(str_what_name))
        return;
    name nm = tz.token<name>();
    if (objects.is_full() || entities.array[eid].objects.is_full()) {
        out.print_all(str_no_room_for_object);
        return;
    }
    Int id = objects.add(nm);
    entities.array[eid].objects.push(id);
    out.print_all(str_new_object_created);
}
static const char str_u_have[] = "u have: ",
                  str_u_have_nothing[] = "u have nothing\n";
static void action_inventory(Int eid, const tokenizer&) {
    Int n = entities.array[eid].objects.len;
    if (n == 0) {
        out.print_all(str_u_have_nothing);
        return;
    }
    joiner carried{};
    for (Int i = 0; i < n; ++i) {
        carried.next(str_u_have);
        objects.array[entities.array[eid].objects.array[i]].nm.print();
    }
    out.println();
}
static const char str_drop_what[] = "drop what\n",
                  str_not_carrying[] = "u do not have that\n",
                  str_dropped[] = "dropped ",
                  str_room_has_too_many_objects[] =
                      "this place has too many objects\n";
static void action_drop(Int eid, tokenizer& tz) {
    if (!tz.next_or_say(str_drop_what))
        return;
    Int found = entities.array[eid].find_object(tz);
    if (found == entities.array[eid].objects.len) {
        out.print_all(str_not_carrying);
        return;
    }
    Int id = entities.array[eid].objects.array[found],
        room_id = entities.array[eid].room_id;
    if (rooms.array[room_id].objs.is_full()) {
        out.print_all(str_room_has_too_many_objects);
        return;
    }
    rooms.array[room_id].objs.push(id);
    entities.array[eid].objects.delete_index(found);
    out.print_all(str_dropped);
    tz.print();
    out.println();
}
static const char str_give_what[] = "give what\n",
                  str_give_to_whom[] = "give to whom\n",
                  str_is_not_here[] = " is not here\n", str_gave[] = "gave ",
                  str_to[] = " to ",
                  str_has_too_many_objects[] = " has too many objects\n";
static void action_give(Int eid, tokenizer& tz) {
    if (!tz.next_or_say(str_give_what))
        return;
    Int found = entities.array[eid].find_object(tz);
    if (found == entities.array[eid].objects.len) {
        out.print_all(str_not_carrying);
        return;
    }
    Int id = entities.array[eid].objects.array[found];
    name object_name = objects.array[id].nm;
    if (!tz.next_or_say(str_give_to_whom))
        return;
    Int room_id = entities.array[eid].room_id;
    const id_list& es = rooms.array[room_id].ents;
    Int to = entities.len;
    for (Int i = 0; i < es.len; ++i) {
        Int e = es.array[i];
        if (e == eid)
            continue;
        if (tz.is(entities.array[e].nm)) {
            to = e;
            break;
        }
    }
    if (to == entities.len) {
        tz.print();
        out.print_all(str_is_not_here);
        return;
    }
    if (entities.array[to].objects.is_full()) {
        entities.array[to].nm.print();
        out.print_all(str_has_too_many_objects);
        return;
    }
    entities.array[to].objects.push(id);
    entities.array[eid].objects.delete_index(found);
    out.print_all(str_gave);
    object_name.print();
    out.print_all(str_to);
    entities.array[to].nm.print();
    out.println();
    message_text t;
    t.len = 0;
    memset(t.array, 0, sizeof t.array);
    t.add(str_gave);
    t.append(entities.array[to].nm);
    t.add(str_space);
    t.append(object_name);
    notify_room(room_id, eid, message_event, t);
}
static const char str_tell_whom[] = "tell whom\n",
                  str_tell_what[] = "tell what\n",
                  str_does_not_exist[] = " does not exist\n",
                  str_has_too_many_messages[] = " has too many messages\n";
static void action_tell(Int eid, tokenizer& tz) {
    if (!tz.next_or_say(str_tell_whom))
        return;
    Int to = entities.len;
    for (Int i = 0; i < entities.len; ++i)
        if (tz.is(entities.array[i].nm)) {
            to = i;
            break;
        }
    if (to == entities.len) {
        tz.print();
        out.print_all(str_does_not_exist);
        return;
    }
    if (entities.array[to].msgs.is_full()) {
        tz.print();
        out.print_all(str_has_too_many_messages);
        return;
    }
    tz.to_end();
    if (tz.is_empty()) {
        out.print_all(str_tell_what);
        return;
    }
    message_text t = tz.token<message_text>();
    entities.array[to].msgs.add(eid, message_told, t);
}
static const char str_say_what[] = "say what\n";
static void action_say(Int eid, tokenizer& tz) {
    tz.to_end();
    if (tz.is_empty()) {
        out.print_all(str_say_what);
        return;
    }
    message_text t = tz.token<message_text>();
    notify_room(entities.array[eid].room_id, eid, message_said, t);
}
static const char str_which_sector[] = "which sector\n",
                  str_not_an_int[] = "not an integer\n",
                  str_sector_written[] = "sector written\n",
                  str_text_too_long[] = "text too long\n";
bool tokenizer::next_sector_or_say(Int& sector) {
    if (!next_or_say(str_which_sector))
        return false;
    if (!to_int(sector)) {
        out.print_all(str_not_an_int);
        return false;
    }
    return true;
}
static void transfer(long call, Int sector, char* data) {
    long fd = sys(SYS_openat, -100, long("sdcard"), 2, 0);
    if (fd < 0 || seek(fd, sector * 512) < 0 ||
        sys(call, fd, long(data), 512) != 512)
        exit_(248);
    sys(SYS_close, fd);
}
static void action_sector_write(Int, tokenizer& tz) {
    Int sector = 0;
    if (!tz.next_sector_or_say(sector))
        return;
    tz.to_end();
    if (tz.len() > 512) {
        out.print_all(str_text_too_long);
        return;
    }
    char data[512];
    memset(data, 0, sizeof data);
    memcpy(data, &tz.string.array[tz.start], size_t(tz.len()));
    transfer(SYS_write, sector, data);
    out.print_all(str_sector_written);
}
static void action_sector_read(Int, tokenizer& tz) {
    Int sector = 0;
    if (!tz.next_sector_or_say(sector))
        return;
    char data[512];
    memset(data, 0, sizeof data);
    transfer(SYS_read, sector, data);
    Int n = 512;
    for (Int i = 0; i < 512; ++i)
        if (data[i] == 0) {
            n = i;
            break;
        }
    out.print(data, n);
    out.println();
}
static const char str_ascii_art[] = "\
                                   oOo.o.\n\
          frameless osca          oOo.oOo\n\
       __________________________  .oOo.\n\
      O\\        -_   .. \\    ___ \\   ||\n\
     O  \\                \\   \\ \\\\ \\ //\\\\\n\
    o   /\\      fpga      \\   \\|\\\\ \\\n\
   .   //\\\\      rv32i     \\   ||   \\\n\
    .  \\\\/\\\\      baz       \\  \\_\\   \\\n\
     .  \\\\//\\________________\\________\\\n\
      .  \\/_/, \\\\\\--\\\\..\\\\ - /\\_____  /\n\
       .  \\ \\ . \\\\\\__\\\\__\\\\./ / \\__/ /\n\
        .  \\ \\ , \\    \\\\ ///./ ,/./ /\n\
         .  \\ \\___\\ sticky notes / /\n\
          .  \\/\\________________/ /\n\
     ./\\.  . / /                 /\n\
     /--\\   .\\/_________________/\n\
          ___.                 .\n\
         |o o|. . . . . . . . .\n\
         /| |\\ . .\n\
     ____       . .\n\
    |O  O|       . .\n\
    |_ -_|        . .\n\
     /||\\\n\
       ___\n\
      /- -\\\n\
     /\\_-_/\\\n\
       | |\n\
\n";
static const char str_creation_script[] = "\
rnm roome\n\
rnt todo: find an exit\n\
rn none roome\n\
go none\n\
rnm office\n\
go roome\n\
en me\n";
static const char str_hello[] = "\nwelcome to adventure #7\n    type 'help'\n";
static const char str_prompt[] = " > ";
static const char str_turn_end[] = "--\n";
static const char str_help[] = "\
  help: this message\n\
  go to: go <exit>\n\
  end the program: go home\n\
  inventory: i\n\
  create new object: on <name>\n\
  drop object: d <object>\n\
  give object: g <object> <entity>\n\
  tell entity: t <entity> <message>\n\
  say to room: s <text>\n\
  new room: rn <to exit> <from exit>\n\
  set room name: rnm <name>\n\
  set room description: rd <text>\n\
  set room note: rnt <text>\n\
  new entity: en <name>\n\
  write text to sd card sector: sdw <sector> <text>\n\
  read text from sd card sector: sdr <sector>\n\
";
static void action_help(Int, const tokenizer&) { out.print_all(str_help); }

static void parse_input(Int eid, tokenizer& tz) {
    tz.next();
    if (tz.is_array("help"))
        action_help(eid, tz);
    else if (tz.is_array("go"))
        action_go(eid, tz);
    else if (tz.is_array("i"))
        action_inventory(eid, tz);
    else if (tz.is_array("on"))
        action_new_object(eid, tz);
    else if (tz.is_array("d"))
        action_drop(eid, tz);
    else if (tz.is_array("g"))
        action_give(eid, tz);
    else if (tz.is_array("t"))
        action_tell(eid, tz);
    else if (tz.is_array("s"))
        action_say(eid, tz);
    else if (tz.is_array("rn"))
        action_new_room(eid, tz);
    else if (tz.is_array("rnm"))
        action_set_room_name(eid, tz);
    else if (tz.is_array("rd"))
        action_set_room_description(eid, tz);
    else if (tz.is_array("rnt"))
        action_set_room_note(eid, tz);
    else if (tz.is_array("en"))
        action_new_entity(eid, tz);
    else if (tz.is_array("sdw"))
        action_sector_write(eid, tz);
    else if (tz.is_array("sdr"))
        action_sector_read(eid, tz);
    else
        out.print_all(str_not_understood);
}
static void run_creation_script() {
    out.set_silenced(true);
    tokenizer tz{};
    Int line_start = 0;
    for (Int i = 0; i < Int(sizeof str_creation_script - 1); ++i)
        if (str_creation_script[i] == '\n') {
            tz.set_line(str_creation_script, line_start, i - line_start);
            parse_input(0, tz);
            line_start = i + 1;
        }
    out.set_silenced(false);
}
extern "C" [[noreturn, gnu::used]] void start_c() {
    run_creation_script();
    out.print_all(str_ascii_art);
    out.print_all(str_hello);
    tokenizer tz{};
    Int eid = 0;
    for (;;) {
        if (eid == entities.len)
            eid = 0;
        entities.array[eid].print_messages();
        out.println();
        rooms.array[entities.array[eid].room_id].print(eid);
        entities.array[eid].nm.print();
        out.print_all(str_prompt);
        if (!tz.input()) {
            out.println();
            exit_(0);
        }
        out.println();
        parse_input(eid, tz);
        out.print_all(str_turn_end);
        ++eid;
    }
}
#ifdef __x86_64__
asm(".globl _start\n_start: xor %ebp, %ebp\n and $-16, %rsp\n call start_c\n");
#else
asm(".globl _start\n_start:\n.option push\n.option norelax\n la gp, "
    "__global_pointer$\n.option pop\n andi sp, sp, -16\n call start_c\n");
#endif
