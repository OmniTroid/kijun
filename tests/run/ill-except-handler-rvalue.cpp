// expect: ill-formed
// [except.handle]/1: a handler of rvalue reference type.
int main() { try { } catch (int&&) { } return 0; }
