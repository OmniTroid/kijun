// expect: not in the reference yet
// [stmt.pre]/4, [dcl.struct.bind]: a structured binding declaration as a condition (S79: stops, "a structured binding
// declaration in a condition"; this program, which needs a conversion function to be well-formed, stops at that first)
struct P { int a, b; explicit operator bool() const { return a != 0; } };
int main() { P p{1, 0}; if (auto [a, b] = p) return a - 1; return 0; }
