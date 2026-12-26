// expect: ill-formed
// [except.handle]/1: a handler of an incomplete class type.
struct S;
int main() { try { } catch (S) { } return 0; }
