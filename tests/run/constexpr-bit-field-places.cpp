// expect: exit 0
// [class.bit]/4: bit-fields of a union's active member, of a base class of an aggregate, of an array element and of a
// class temporary, read in constant expressions (S49); [class.bit]/2: unnamed bit-fields, zero-width ones included, are
// not members and take no initializer
union U { int i; unsigned b : 3; };
struct B { int s : 3; };
struct D : B { unsigned u : 2; };
struct P { unsigned a : 2; unsigned : 0; unsigned : 3; unsigned c : 4; };
constexpr U u{.b = 6};
constexpr D d{{3}, 2};
constexpr P p[2] = {{1, 9}, {2, 15}};
static_assert(u.b == 6);
static_assert(d.s == 3 && d.u == 2 && static_cast<const B&>(d).s == 3);
static_assert(p[0].a == 1 && p[0].c == 9 && p[1].c == 15);
static_assert(D{{-4}, 1}.s == -4 && P{3, 12}.c == 12);
int main() { return u.b == 6 && d.s == 3 && p[1].c == 15 ? 0 : 1; }
