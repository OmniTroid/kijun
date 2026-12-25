// expect: exit 127
// Reference, const and enumeration members; const objects ([expr.ref]/8, [dcl.init.general]/7)
enum Color { red, green };
struct Ref { int& r; const int& c; };
struct Cst { const int k; Color col; };
struct Empty {};
struct Holder { Empty e; };
int main() {
  int r = 0;
  int x = 1, y = 2;
  Ref a = {x, y};
  a.r = 10;
  if (x == 10 && a.c == 2) r += 1;
  Ref b = a;                     // [class.copy.ctor]/15: the copy refers to the same objects
  b.r++;
  if (x == 11) r += 2;
  Cst c = {7, green};
  Cst d{};
  if (c.k == 7 && c.col == green && d.k == 0 && d.col == red) r += 4;
  const Cst e = c;
  if (e.k + e.col == 8) r += 8;
  const Empty f;                 // [dcl.init.general]/7: const-default-constructible
  const Holder h;
  if (sizeof f == 1 && sizeof h == 1) r += 16;
  Cst arr[2] = {{1, red}, {2, green}};
  const Cst* p = arr;
  if (p[1].k == 2 && (p + 1)->col == green) r += 32;
  int sum = 0;
  for (const Cst* q = arr; q != arr + 2; ++q) sum += q->k;
  if (sum == 3) r += 64;
  return r;
}
