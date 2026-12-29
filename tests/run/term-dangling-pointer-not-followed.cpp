// expect: exit 0
// [basic.start.term]/3, [basic.compound]/6: a pointer value whose storage has ended may be held and overwritten: d holds a
// pointer to an automatic object of main when termination begins, and its hypothetical destruction overwrites it without
// following it, so d has constant destruction (S58: the copy's pointer value points into an allocation whose storage has
// ended, [I], which no evaluation follows here).
struct D { const int* p; int v; constexpr ~D() { p = nullptr; v = 0; } };
D d{nullptr, 1};
int main() { int x = 1; d.p = &x; return 0; }
