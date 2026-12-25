// expect: ill-formed
// [dcl.link]/6: two declarations of one function ([basic.link]/8) that give it different language
// linkages.
int f(int);
extern "C" int f(int);
int main() { return 0; }
