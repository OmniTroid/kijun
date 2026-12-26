// expect: exit 73
// [expr.throw]/2: the exception object's type has no top-level cv-qualifiers: a const int thrown is
// caught by `int&` ([except.handle]/3), which refers to the exception object.
const int c = 5;
int f() { try { throw c; } catch (int& r) { r = 7; return r; } return 0; }
int g() { try { throw c; } catch (const int) { return 3; } return 0; }
int main() { return f() * 10 + g(); }
