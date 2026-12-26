// expect: exit 222
// [expr.cond]/2: one operand a throw-expression, the result of the type and value category of the
// other (an lvalue in h); both throw-expressions, a prvalue of type void.
int f(int x) { return x > 0 ? x : throw 1; }
int g(int x) { x > 0 ? throw 2 : throw 3; return 0; }
int h(int x) { int y = 5; (x ? y : throw 4) = 7; return y; }
int main() { int r = f(2); try { f(0); } catch (int e) { r += e * 10; } try { g(1); } catch (int e) { r += e * 100; } try { g(0); } catch (int e) { r += e; } return (r + h(1)) % 256; }
