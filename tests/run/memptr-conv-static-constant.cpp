// expect: exit 9
// [basic.start.static]/2: a static data member initialized by a conversion of `&B::x` to `int D::*`
// ([conv.mem]/2) is constant-initialized, so `r`, whose dynamic initialization precedes its definition,
// reads it ([basic.start.dynamic]/3)
struct B { int w; int x; };
struct D : B { static int D::* p; };
int read() { D d{}; d.x = 9; return D::p ? d.*D::p : 1; }
int r = read();
int D::* D::p = &B::x;
int main() { return r; }
