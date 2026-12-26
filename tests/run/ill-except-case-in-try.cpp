// expect: ill-formed
// [except.pre]/3, [stmt.label]/3: the compound-statement of a try block is control-flow-limited: a case
// label in it is associated with a switch statement in it.
int main() { switch (1) { case 0: try { case 1: ; } catch (...) { } } return 0; }
