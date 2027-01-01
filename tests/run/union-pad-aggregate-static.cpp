// expect: exit 7
// [dcl.init.aggr]/6, [basic.start.static]/2 (S87; MODEL.md 9.1's S87 [D]): aggregate initializations of unions with static storage
// duration: the member initialized (the first, from {}, or one with a default member initializer) performs no zero-initialization of
// the union, whose bytes keep the zero padding of the static storage (S81's [I]); before S87 `trickPad`'s `padMaybeZero`, the same
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { char c; E e; short s; };
union U { E e; int i; };
union V { P p; int i; };
union W { int i; P p = {1, {}, 2}; };
struct A { U u; int k; };
A g = {};
U h{};
V v{};
W x{};
A y[2] = {{}};
int main() { return rd(&g) + rd(&h) + rd(&v.p.e) + rd(&x.p.e) + rd(&y[1]) + 7; }
