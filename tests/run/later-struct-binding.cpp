// expect: not in the reference yet
// [dcl.struct.bind]: a structured binding declaration
struct P { int a, b; };
int main() { P p{1, 2}; auto [x, y] = p; return x + y; }
