// expect: exit 63
// [stmt.switch]: matching, fallthrough, default, break
int classify(int n) {
  switch (n) {
    case 1: return 10;
    case 2:
    case 3: return 20;        // two labels on one statement
    default: return 30;
    case 4: return 40;        // a case after default
  }
}
int main() {
  int r = 0;
  if (classify(1) == 10 && classify(2) == 20 && classify(3) == 20) r += 1;
  if (classify(4) == 40 && classify(9) == 30) r += 2;
  int f = 0;
  switch (2) { case 1: f += 1; case 2: f += 2; case 3: f += 4; break; case 4: f += 8; }
  if (f == 6) r += 4;                       // control continues across labels
  int none = 5;
  switch (none) { case 1: none = 0; }
  if (none == 5) r += 8;                    // no match and no default: nothing runs
  const int K = 3;
  switch (K + 1) { case K + 1: r += 16; break; default: r += 100; }
  unsigned char c = 255;
  switch (c) { case 255: r += 32; break; case -1: r += 200; break; }   // promoted to int
  return r;
}
