// expect: exit 123
// [expr.throw]/2: an array operand is converted to a pointer; [except.handle]/2: a handler of array
// type is adjusted to a pointer.
int a[3] = {1, 2, 3};
int f() { try { throw a; } catch (int* p) { return p == a ? p[1] : 9; } return 0; }
int g() { try { throw a; } catch (int q[5]) { return q == a ? q[2] : 9; } return 0; }
int h() { try { throw "ab"; } catch (const char* s) { return s[1]; } return 0; }
int main() { return f() * 10 + g() + (h() == 'b') * 100; }
