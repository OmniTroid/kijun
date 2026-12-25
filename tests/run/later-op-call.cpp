// expect: not in the reference yet
// [over.call]: a function call operator
struct F { int operator()(int x) const { return x * 2; } };
int main() { F f; return f(3); }
