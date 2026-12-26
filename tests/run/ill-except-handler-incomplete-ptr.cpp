// expect: ill-formed
// [except.handle]/1: a handler of pointer to an incomplete type other than cv void.
struct S;
int main() { try { } catch (S*) { } return 0; }
