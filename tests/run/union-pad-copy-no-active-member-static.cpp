// expect: exit 7
// [class.copy.ctor]/16, [class.copy.assign]/13, [basic.start.static]/2 (S88): the copy of a static union without an active member (its
// bytes zero) into `v` and `w`: their byte is `g`'s, 0 (`w`'s member `i` no longer active). Clang 21 and GCC 16 exit 7. Before S88 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
U g;
int main() { U v = g; U w{.i = 3}; w = g; return rd(&v) + rd(&w) + 7; }
