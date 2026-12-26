// expect: not in the reference yet
// [except.pre]/1, /4: a function-try-block
int f() try { throw 1; } catch (int e) { return e + 1; }
int main() { return f(); }
