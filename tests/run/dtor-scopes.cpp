// expect: exit 0
// Automatic variables are destroyed in the reverse order of their construction when control
// leaves their block, by its end, break, continue or return ([stmt.dcl]/2, [class.dtor]/14);
// the members of a class after its destructor's body, in the reverse order of their
// declaration (/13); array elements in the reverse order of their construction
extern "C" int putchar(int);
struct T {
  char c;
  T(char x) : c(x) { putchar('+'); putchar(c); }
  ~T() { putchar('-'); putchar(c); }
};
struct Pair {
  T a, b;
  Pair() : a('a'), b('b') {}
  ~Pair() { putchar('~'); }
};
struct Implicit { T x; int n; T y; };   // the implicit destructor destroys x and y
int early(int k) {
  T e('e');
  if (k) { T f('f'); return 1; }
  T g('g');
  return 0;
}
int main() {
  { T a('1'); T b('2'); { T c('3'); } T d('4'); }
  putchar('\n');
  { Pair p; }
  putchar('\n');
  { Implicit i = {T('x'), 0, T('y')}; }
  putchar('\n');
  { T arr[3] = {T('p'), T('q'), T('r')}; }
  putchar('\n');
  for (int i = 0; i < 3; i++) { T l('0' + i); if (i == 0) continue; if (i == 1) break; }
  putchar('\n');
  early(1);
  putchar('\n');
  early(0);
  putchar('\n');
  switch (2) { case 1: case 2: { T s('s'); break; } }
  putchar('\n');
  return 0;
}
