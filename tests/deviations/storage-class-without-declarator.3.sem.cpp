// expect: ill-formed
// [dcl.stc]/1, /4: a named union without declarators is not an anonymous union, so the
// init-declarator-list of a declaration with static is not empty
static union U { int a; };
int main() { return 0; }
