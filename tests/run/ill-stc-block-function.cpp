// expect: ill-formed
// [dcl.stc]/4: no static function declarations within a block
int main() { static int f(); return 0; }
