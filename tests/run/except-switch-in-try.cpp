// expect: exit 2
// [except.pre]/3, [stmt.label]/3: the labels of a switch statement inside a try block are in it.
int main() { int r = 0; try { switch (2) { case 1: r = 1; break; case 2: r = 2; break; default: r = 3; } } catch (...) { } return r; }
