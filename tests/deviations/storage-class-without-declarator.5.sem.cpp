// expect: ill-formed
// [dcl.stc]/1, /4: a named union without declarators in a block, with static
int main() { static union U { int x; }; return 0; }
