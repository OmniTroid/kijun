// expect: ill-formed
// [dcl.init.list]/3.10, [over.match.list]/1: the temporary a reference member binds is copy-list-initialized, which
// selects no explicit constructor
struct E { explicit E(int) {} };
struct C { const E& e; };
int main() { C x{{1}}; return 0; }
