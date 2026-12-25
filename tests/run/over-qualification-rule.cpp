// expect: exit 12
// [over.ics.rank]/3.2.5: int** to int* const* and int** to const int* const* differ only in their
// qualification conversions, and const (const int* const*) is reference-compatible with
// int* const*, so the first is better; neither is a subsequence of the other (/3.2.1)
int f(int* const*) { return 1; }
int f(const int* const*) { return 2; }
int main() {
  int i = 0;
  int* p = &i;
  int** pp = &p;
  const int* q = &i;
  const int** qq = &q;
  return f(pp) * 10 + f(qq);
}
