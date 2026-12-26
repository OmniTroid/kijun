// expect: ill-formed
// [except.handle]/1: a handler of reference to an incomplete type.
struct S;
int main() { try { } catch (S&) { } return 0; }
