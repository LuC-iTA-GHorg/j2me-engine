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

    // 12 nested calls of 100 arguments: more than 1024 words on the operand stack (max_stack 1189)
    static int sum100(
            int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, int a9,
            int a10, int a11, int a12, int a13, int a14, int a15, int a16, int a17, int a18, int a19,
            int a20, int a21, int a22, int a23, int a24, int a25, int a26, int a27, int a28, int a29,
            int a30, int a31, int a32, int a33, int a34, int a35, int a36, int a37, int a38, int a39,
            int a40, int a41, int a42, int a43, int a44, int a45, int a46, int a47, int a48, int a49,
            int a50, int a51, int a52, int a53, int a54, int a55, int a56, int a57, int a58, int a59,
            int a60, int a61, int a62, int a63, int a64, int a65, int a66, int a67, int a68, int a69,
            int a70, int a71, int a72, int a73, int a74, int a75, int a76, int a77, int a78, int a79,
            int a80, int a81, int a82, int a83, int a84, int a85, int a86, int a87, int a88, int a89,
            int a90, int a91, int a92, int a93, int a94, int a95, int a96, int a97, int a98, int a99) {
        return a0 * 3 + a98 - a99;
    }

    static int deepStack(int x) {
        return
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
            sum100(
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x,
                x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x
            ))))))))))));
    }

    public static void main(String[] args) {
        intOps();
        longOps();
        floatOps();
        counters();
        p("deep", deepStack(5));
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
