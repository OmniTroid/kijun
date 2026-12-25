// expect: exit 63
// Evaluations the draft sequences, so none of these is undefined
int bump(int* p) { return ++*p; }
int main() {
  int r = 0;
  int i = 1;
  i = i++ + 1;                               // [expr.assign]/1: the right operand first
  if (i == 2) r += 1;
  int a[4];
  a[0] = a[1] = a[2] = a[3] = 0;
  i = 0;
  a[i] = i++;                                // the index is evaluated after the right operand
  if (a[1] == 0 && i == 1) r += 2;
  i = 1;
  int s = i << i++;                          // [expr.shift]/4: E1 before E2
  if (s == 2) r += 4;
  i = 0;
  int c = (i++, i++, i);                     // [expr.comma]
  if (c == 2) r += 8;
  int n = 0;
  int t = bump(&n) + bump(&n);               // calls are indeterminately sequenced, not unsequenced
  if (t == 3) r += 16;
  i = 5;
  i += i++;                                  // [expr.assign]/6 with /1
  if (i == 11) r += 32;
  return r;
}
