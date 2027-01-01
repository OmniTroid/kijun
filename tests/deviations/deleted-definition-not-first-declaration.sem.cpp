// expect: ill-formed
// [dcl.fct.def.delete]/4's example: a deleted definition of a constructor outside its class is not the first declaration
struct sometype { sometype(); };
sometype::sometype() = delete;
int main() { return 0; }
