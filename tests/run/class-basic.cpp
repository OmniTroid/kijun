// expect: exit 255
// [class.pre], [class.mem.general], [expr.ref]: data members, member access, nested
// class types, arrays of classes, pointers to classes and to their members
struct Point { int x, y; };
struct Rect { Point lo, hi; const char* name; };
class Pair { public: long a; short b[3]; };
struct Node { int value; Node* next; };   // [class.mem.general]/20: a pointer to the incomplete class
int area(Rect r) { return (r.hi.x - r.lo.x) * (r.hi.y - r.lo.y); }
Point mid(const Rect& r) {
  Point p;
  p.x = (r.lo.x + r.hi.x) / 2;
  p.y = (r.lo.y + r.hi.y) / 2;
  return p;
}
int main() {
  int r = 0;
  Rect rc;
  rc.lo.x = 1; rc.lo.y = 2; rc.hi.x = 5; rc.hi.y = 8;
  rc.name = "box";
  if (area(rc) == 24 && rc.name[1] == 'o') r += 1;
  Point m = mid(rc);
  if (m.x == 3 && m.y == 5) r += 2;
  Rect* p = &rc;
  p->hi.y = 10;
  int* py = &p->hi.y;
  *py += 1;
  if (rc.hi.y == 11 && (*p).lo.x == 1) r += 4;
  Pair q;
  q.a = 7; q.b[0] = 1; q.b[1] = 2; q.b[2] = 3;
  short* s = q.b;
  if (s[2] + q.a == 10 && q.b + 3 == s + 3) r += 8;
  Point ps[3];
  for (int i = 0; i < 3; i++) { ps[i].x = i; ps[i].y = i * i; }
  Point* e = &ps[2];
  if (e->y == 4 && (e - 1)->x == 1 && e - ps == 2) r += 16;
  Node c = {3, nullptr}, b = {2, &c}, a = {1, &b};
  int sum = 0;
  for (Node* n = &a; n; n = n->next) sum += n->value;
  if (sum == 6) r += 32;
  Point t = m;          // [class.copy.ctor]/15
  t.x = 100;
  if (m.x == 3 && t.x == 100) r += 64;
  m = t;                // [class.copy.assign]/12
  if (m.x == 100 && m.y == 5) r += 128;
  return r;
}
