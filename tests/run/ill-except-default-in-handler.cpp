// expect: ill-formed
// [except.pre]/3, [stmt.label]/3: the compound-statement of a handler is control-flow-limited: a default
// label in it is associated with a switch statement in it.
int main() { switch (1) { case 0: try { } catch (...) { default: ; } } return 0; }
