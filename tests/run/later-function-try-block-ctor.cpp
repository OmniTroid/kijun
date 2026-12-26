// expect: not in the reference yet
// [except.pre]/4: a function-try-block of a constructor, whose handler rethrows when control reaches its
// end ([except.handle]/14)
int f(int x) { if (x) throw x; return 0; }
struct C { int i; C(int x) try : i(f(x)) { } catch (int) { } };
int main() { try { C c(3); } catch (int e) { return e; } return 0; }
