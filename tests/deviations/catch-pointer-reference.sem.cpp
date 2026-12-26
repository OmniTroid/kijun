// expect: exit 7
// [except.handle]/3: a thrown D* converts to B* only for a handler of type cv B* or const B*&; `B*&` is
// neither, and B* is not D*, so the `...` handler gets control.
struct B { }; struct D : B { };
D d;
int main() { try { throw &d; } catch (B*& p) { return p ? 6 : 5; } catch (...) { return 7; } }
