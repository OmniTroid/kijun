// expect: exit 0
// [expr.const.init]/2, /3, [expr.prim.this]: a constexpr variable whose constructor stores `this`: the pointer value
// points to the variable, which has static storage duration, so it is constexpr-referenceable
struct S { const S* self; int v; constexpr S(int x) : self(this), v(x) {} };
constexpr S s(4);
static_assert(s.self == &s && s.self->v == 4);
int main() { return s.self == &s ? 0 : 1; }
