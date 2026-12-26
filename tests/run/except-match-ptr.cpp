// expect: exit 31
// [except.handle]/3: a handler of pointer type matches an exception object of pointer type that converts
// to it by a standard pointer conversion to an unambiguous public base class or to void, by a
// qualification conversion, or both; a reference to const pointer as well ([except.handle]/15).
struct B { int m; }; struct D : B { int n; };
D d; int i;
int f() { try { throw &d; } catch (const B* p) { return p == &d ? 1 : 9; } return 0; }
int g() { try { throw &i; } catch (const int* p) { return p == &i ? 2 : 9; } return 0; }
int k() { try { throw &i; } catch (const int* const& p) { return p == &i ? 3 : 9; } return 0; }
int l() { try { throw &d; } catch (void* p) { return p == &d ? 4 : 9; } return 0; }
int m() { try { throw &d; } catch (const B* const& p) { return p == &d ? 5 : 9; } return 0; }
int main() { return (f() == 1) + (g() == 2) * 2 + (k() == 3) * 4 + (l() == 4) * 8 + (m() == 5) * 16; }
