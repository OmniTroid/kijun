// expect: undefined
// [intro.execution]/10, [intro.memory]/3: adjacent bit-fields are one memory location
struct S { int a : 3; int b : 3; } s; int main() { return (s.a = 1) + (s.b = 2); }
