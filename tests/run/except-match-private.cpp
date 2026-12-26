// expect: exit 240
// [except.handle]/3: a private base class, and an ambiguous base class, of the exception object's class
// are not matched by a handler of that base class.
struct B { }; struct D : private B { };
struct A { }; struct L : A { }; struct R : A { }; struct M : L, R { };
int f() { try { throw D(); } catch (B&) { return 1; } catch (...) { return 2; } }
int g() { try { throw M(); } catch (A&) { return 3; } catch (L&) { return 4; } return 0; }
int main() { return f() * 100 + g() * 10 + 0; }
