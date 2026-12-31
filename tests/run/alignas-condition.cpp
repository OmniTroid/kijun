// expect: exit 10
// [stmt.pre]/1, [dcl.align]/1 (S79; S77 stopped): alignment-specifiers of a condition-declaration, at its start (MODEL.md 14's
// S79 [I]: appertaining to the decision variable, as [dcl.pre]/4 says of a simple-declaration's) and after its declarator-id
// ([dcl.meaning.general]/1), in every statement with a condition; the variable's storage aligned (Program.objAligns)
int main() {
  int s = 0;
  if (alignas(8) int i = 1) s += i;
  for (int k = 0; alignas(16) int j = 2 - k; ++k) s += j;
  switch (alignas(8) int x alignas(16) = 3) { case 3: s += x; }
  if (int m alignas(32) = 4) s += m - 1;
  while (alignas(int) int n = 0) {}
  return s;
}
