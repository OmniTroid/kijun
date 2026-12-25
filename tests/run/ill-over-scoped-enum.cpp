// expect: ill-formed
// [conv.integral]/1, [conv.prom]/3: a scoped enumeration has no implicit conversion, so neither
// function is viable ([over.match.viable]/4)
enum class E { a };
int f(int) { return 1; }
int f(long) { return 2; }
int main() { return f(E::a); }
