// Objects: virtual and interface dispatch, super calls (also to a runtime class), abstract classes, static initialization order on first
// use, field hiding, private methods, instanceof / checkcast, long and double locals and fields, and a
// garbage-collection stress (many short-lived strings while long-lived objects must survive).
public class TestObjects {
    interface Shape {
        int area();

        String name();
    }

    interface Named {
        String name();
    }

    static abstract class Base implements Shape, Named {
        int id = 1;
        static int created;

        Base() {
            created++;
        }

        public String name() {
            return "base";
        }

        String describe() {
            StringBuffer b = new StringBuffer(name());
            b.append(':').append(area());
            return b.toString();
        }
    }

    static class Square extends Base {
        int id = 2; // hides Base.id
        int side;

        Square(int s) {
            side = s;
        }

        public int area() {
            return side * side;
        }

        public String name() {
            return "square";
        }
    }

    static class Cube extends Square {
        Cube(int s) {
            super(s);
        }

        public int area() {
            return 6 * super.area();
        }

        private int secret() {
            return 99;
        }

        String describe() {
            StringBuffer b = new StringBuffer(super.describe());
            b.append('/').append(secret());
            return b.toString();
        }
    }

    static class Lazy {
        static String log = "";
        static int value = init();

        static int init() {
            TestObjects.order.append("Lazy;");
            return 17;
        }
    }

    static StringBuffer order = new StringBuffer();
    static long bigField = 1L << 40;
    static double ratio = 0.125;

    static long mix(long a, double b, int c, long d) {
        return a + (long) (b * 1000) + c + d;
    }

    static void dispatch() {
        Shape[] shapes = {new Square(3), new Cube(2)};
        for (int i = 0; i < shapes.length; i++) {
            System.out.println(shapes[i].area());
            System.out.println(shapes[i].name());
            System.out.println(((Base) shapes[i]).describe());
            System.out.println(shapes[i] instanceof Cube);
            System.out.println(((Named) shapes[i]).name());
        }
        Square sq = new Cube(1);
        Base bs = sq;
        System.out.println(sq.id);
        System.out.println(bs.id);
        System.out.println(Base.created);
        Object o = sq;
        try {
            Named n = (Named) o;
            System.out.println(n.name());
            Lazy l = (Lazy) o;
            System.out.println(l == null);
        } catch (ClassCastException e) {
            System.out.println("CCE");
        }
    }

    static void statics() {
        order.append("before;");
        int v = Lazy.value;
        order.append("after;");
        System.out.println(order.toString());
        System.out.println(v);
        System.out.println(mix(bigField, ratio, -5, -bigField));
    }

    static void gcStress() {
        Square keep = new Square(7);
        String last = null;
        int total = 0;
        for (int i = 0; i < 200000; i++) {
            StringBuffer b = new StringBuffer();
            b.append("item").append(i);
            last = b.toString();
            total += last.length();
            if ((i & 1023) == 0) {
                int[] garbage = new int[256];
                garbage[0] = i;
                total += garbage[0] & 1;
            }
        }
        System.gc();
        System.out.println(total);
        System.out.println(last);
        System.out.println(keep.area());
    }

    // super.m() of a class of the runtime (invokespecial of java/lang/Object.equals, looked up at run time)
    static class Plain {
        public boolean equals(Object o) {
            return false;
        }

        boolean same(Object o) {
            return super.equals(o);
        }
    }

    static void superOfRuntime() {
        Plain p = new Plain();
        System.out.println(p.equals(p));
        System.out.println(p.same(p));
        System.out.println(p.same(new Plain()));
    }

    public static void main(String[] args) {
        dispatch();
        statics();
        gcStress();
        superOfRuntime();
    }
}
