// Integer, long, float and double arithmetic with the exact JVM semantics: overflow, division, remainder,
// shifts, conversions. Output is compared line by line with the same class run by `java`.
public class TestArith {
    static void p(String label, int v) {
        StringBuffer b = new StringBuffer();
        b.append(label).append(' ').append(v);
        System.out.println(b.toString());
    }

    static void pl(String label, long v) {
        StringBuffer b = new StringBuffer();
        b.append(label).append(' ');
        System.out.print(b.toString());
        System.out.println(v);
    }

    static int[] ints = {0, 1, -1, 7, -7, 13, 100, Integer.MAX_VALUE, Integer.MIN_VALUE, 0x12345678, -123456789};

    static void intOps() {
        for (int i = 0; i < ints.length; i++) {
            for (int j = 0; j < ints.length; j++) {
                int a = ints[i], b = ints[j];
                int h = a + b;
                h = h * 31 + (a - b);
                h = h * 31 + a * b;
                if (b != 0) {
                    h = h * 31 + a / b;
                    h = h * 31 + a % b;
                }
                h = h * 31 + (a << (b & 63));
                h = h * 31 + (a >> b);
                h = h * 31 + (a >>> b);
                h = h * 31 + (a & b) + (a | b) + (a ^ b);
                h = h * 31 + (a < b ? 1 : 0) + (a == b ? 2 : 0);
                p("int", h);
            }
        }
        p("neg min", -Integer.MIN_VALUE);
        p("min/-1", Integer.MIN_VALUE / ints[2]);
        p("min%-1", Integer.MIN_VALUE % ints[2]);
    }

    static long[] longs = {0L, 1L, -1L, 3L, -3L, 1000000007L, Long.MAX_VALUE, Long.MIN_VALUE, 0x123456789ABCDEFL};

    static void longOps() {
        for (int i = 0; i < longs.length; i++) {
            for (int j = 0; j < longs.length; j++) {
                long a = longs[i], b = longs[j];
                long h = a + b;
                h = h * 31 + (a - b);
                h = h * 31 + a * b;
                if (b != 0) {
                    h = h * 31 + a / b;
                    h = h * 31 + a % b;
                }
                int s = (int) b;
                h = h * 31 + (a << s) + (a >> s) + (a >>> s);
                h = h * 31 + (a & b) + (a | b) + (a ^ b);
                h = h * 31 + (a < b ? 1 : 0) + (a > b ? 2 : 0);
                pl("long", h);
            }
        }
        pl("lmin/-1", Long.MIN_VALUE / longs[2]);
        p("l2i", (int) 0x1234567887654321L);
        pl("i2l", (long) -5);
    }

    static float[] floats = {0.0f, -0.0f, 1.5f, -2.75f, 1e10f, -1e10f, 3.4e38f, 1.0f / 0.0f, -1.0f / 0.0f, 0.0f / 0.0f, 0.1f};

    static void floatOps() {
        for (int i = 0; i < floats.length; i++) {
            float f = floats[i];
            double d = f;
            p("f2i", (int) f);
            pl("f2l", (long) f);
            p("d2i", (int) (d * 3.0));
            pl("d2l", (long) (d * 1e9));
            p("fcmp", (f < 1.0f ? 1 : 0) + (f > 1.0f ? 2 : 0) + (f == f ? 4 : 0) + (f != f ? 8 : 0));
            p("f*1000", (int) (f * 1000.0f));
            p("frem", (int) ((f % 0.75f) * 1000));
            p("f2s", (short) (int) f);
        }
        p("i2b", (byte) 200);
        p("i2c", (char) -1);
        p("i2s", (short) 40000);
        float acc = 0;
        for (int i = 1; i <= 100; i++)
            acc += 1.0f / i;
        p("harmonic", (int) (acc * 1000000));
        double sq = Math.sqrt(2.0);
        pl("sqrt2", (long) (sq * 1e15));
    }

    static void counters() {
        int x = 5;
        x += 1000;
        x -= 3;
        x++;
        p("iinc", x);
        long big = 1;
        for (int i = 0; i < 70; i++)
            big *= 3;
        pl("3^70 wraps", big);
        int ov = Integer.MAX_VALUE;
        ov++;
        p("max+1", ov);
        p("abs min", Math.abs(Integer.MIN_VALUE));
        p("max", Math.max(-3, 7) * 10 + Math.min(-3, 7));
    }

    public static void main(String[] args) {
        intOps();
        longOps();
        floatOps();
        counters();
        try {
            p("div0", ints[1] / ints[0]);
        } catch (ArithmeticException e) {
            System.out.println(e.getMessage());
        }
        try {
            pl("ldiv0", longs[1] % longs[0]);
        } catch (ArithmeticException e) {
            System.out.println(e.getMessage());
        }
    }
}
