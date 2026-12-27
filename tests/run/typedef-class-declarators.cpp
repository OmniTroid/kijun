// expect: exit 0
// [dcl.typedef]/4: the typedef name for linkage purposes is the first typedef-name declared to be of the
// class's type, and the other declarators declare type aliases of compound types: the paragraph's
// `typedef struct { } *ps, S;`, two names of one class, pointer and array declarators only, the
// decl-specifier `typedef` after the class-specifier ([dcl.spec.general]/1), a redeclaration of the
// typedef-name ([dcl.typedef]/1, [basic.scope.scope]/6), and a named class with typedef-names
typedef struct { int v; } *ps, S;
typedef struct { int a; } A, B, *PA, AA[2];
typedef struct { int w; } *OnlyP, OnlyA[3];
struct { int r; } typedef R, *PR;
typedef A A;
typedef struct Named { int n; } TN, *PTN, TNA[2];
int main() {
  S s{1};
  ps p = &s;
  A a{2};
  B b = a;
  PA pa = &b;
  AA arr{{3}, {4}};
  OnlyA oa{{5}, {6}, {7}};
  OnlyP op = &oa[1];
  R r{8};
  PR pr = &r;
  TN tn{9};
  Named nm = tn;
  PTN ptn = &nm;
  TNA tna{{10}, {11}};
  if (p->v + pa->a + arr[1].a + op->w + pr->r + ptn->n + tna[0].n != 1 + 2 + 4 + 6 + 8 + 9 + 10) return 1;
  if (sizeof(AA) != 2 * sizeof(A) || sizeof(OnlyA) != 3 * sizeof(int)) return 2;
  return 0;
}
