// expect: exit 56
// [stmt.switch]/4 and /5: a case label inside a nested statement
int main() {
  int count = 8, sum = 0, n = (count + 3) / 4;
  switch (count % 4) {
    case 0: do { sum += 1;
    case 3:      sum += 2;
    case 2:      sum += 3;
    case 1:      sum += 4;
            } while (--n > 0);
  }
  int k = 0;
  for (int i = 0; i < 4; i++) {
    switch (i) { case 0: continue; case 2: break; default: k += i; }   // continue targets the loop
    k += 10;
  }
  return sum + k + 2;
}
