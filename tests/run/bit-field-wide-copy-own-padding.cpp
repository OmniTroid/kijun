// expect: exit 7
// [class.copy.assign]/12, [class.copy.ctor]/15, [class.bit]/1 (S88; S81's [I] on the memberwise copy, MODEL.md 9.1's S82 [I]): the copy
// of a class with a bit-field wider than its type makes its extra bits' bytes not known (a store to the bit-field), and leaves the
// class's other padding (its empty member `e`'s byte) the destination's, zero for static storage duration. Before S88 the copy made
// the whole class's padding not known (a stop). Clang 21 and GCC 16 exit 7
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct W { E e; int x : 40; };
W g{{}, 5};
W d;
int main() { d = g; W c = g; return rd(&d.e) + (c.x - 5) + (d.x - 5) + 7; }
