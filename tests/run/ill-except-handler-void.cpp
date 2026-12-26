// expect: ill-formed
// [except.handle]/1: a handler of type void, an incomplete type.
int main() { try { } catch (void) { } return 0; }
