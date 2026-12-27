// expect: exit 2
// [basic.link]/6: a block-scope declaration of a function declared static before it names it
static int g() { return 2; }
int main() { int g(); return g(); }
