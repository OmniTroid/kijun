// expect: not in the reference yet
// [dcl.stc]/5: an extern declaration of a variable
extern int x;
int x = 3;
int main() { return x; }
