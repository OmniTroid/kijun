// expect: exit 4
// [class.name]/2, note, the first example made a program: plain `stat` defines a variable of the class
// before the function `stat` is declared, after which `struct stat` is needed to name the class
// ([basic.lookup.general]/4, [basic.lookup.elab]/1)
struct stat { int a; };
stat gstat = {4};
int stat(struct stat* p) { return p->a; }
int f() {
  struct stat* ps = &gstat;
  return stat(ps);
}
int main() { return f(); }
