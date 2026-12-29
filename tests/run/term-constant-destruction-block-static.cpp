// expect: exit 6
// [basic.start.term]/3, [stmt.dcl]/4: a block variable with static storage duration is destroyed if and only if it was
// constructed; the constructed one, of a class with a user-provided constexpr destructor that modifies only it, has constant
// destruction (S58: found at the start of termination); the other is never constructed and so never destroyed.
struct D { int v; constexpr ~D() { v = 0; } };
D* f() { static D s{6}; return &s; }
D* g() { static D u{7}; return &u; }
int main() { return f()->v; }
