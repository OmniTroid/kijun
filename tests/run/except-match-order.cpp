// expect: exit 7
// [except.handle]/4: the handlers of a try block are tried in order; a handler of a derived class
// after one of its base class is never reached.
struct B { int k = 1; }; struct D : B { D() { k = 2; } };
int f() { try { throw D(); } catch (B& b) { return 10 + b.k; } catch (D& d) { return 20 + d.k; } return 0; }
int g() { try { throw D(); } catch (D& d) { return 30 + d.k; } catch (B& b) { return 40 + b.k; } return 0; }
int h() { try { throw B(); } catch (D& d) { return 50 + d.k; } catch (B& b) { return 60 + b.k; } return 0; }
int main() { return (f() == 12) + (g() == 32) * 2 + (h() == 61) * 4; }
