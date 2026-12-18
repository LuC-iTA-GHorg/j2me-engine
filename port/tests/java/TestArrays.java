// Arrays of every primitive type and of objects, multi-dimensional arrays (multianewarray and arrays of
// arrays), arraycopy, covariance, instanceof and checkcast on arrays, default values.
public class TestArrays {
    static int sum(int[] a) {
        int s = 0;
        for (int i = 0; i < a.length; i++)
            s += a[i];
        return s;
    }

    static void primitives() {
        byte[] b = new byte[4];
        b[0] = (byte) 250;
        b[1] = 127;
        b[2] = (byte) (b[1] + 1);
        System.out.println(b[0] + b[1] + b[2] + b[3]);
        char[] c = {'J', 'a', 'v', 'a'};
        c[1] = (char) (c[1] + 1);
        System.out.println(new String(c));
        short[] s = new short[2];
        s[0] = (short) 70000;
        System.out.println(s[0]);
        long[] l = {Long.MAX_VALUE, 2};
        l[1] += l[0];
        System.out.println(l[1]);
        float[] f = {0.5f, 0.25f};
        System.out.println((int) ((f[0] + f[1]) * 100));
        double[] d = new double[3];
        d[2] = 1.0 / 3;
        System.out.println((long) (d[2] * 1e12));
        boolean[] z = new boolean[2];
        z[1] = true;
        System.out.println(z[0]);
        System.out.println(z[1]);
    }

    static void multi() {
        int[][] grid = new int[3][4];
        for (int y = 0; y < 3; y++)
            for (int x = 0; x < 4; x++)
                grid[y][x] = y * 10 + x;
        System.out.println(sum(grid[2]));
        int[][][] cube = new int[2][3][4];
        cube[1][2][3] = 9;
        System.out.println(cube[1][2][3] + cube.length * 100 + cube[0].length * 10 + cube[0][0].length);
        int[][] jag = new int[3][];
        for (int i = 0; i < 3; i++)
            jag[i] = new int[i + 1];
        System.out.println(jag[2].length);
        String[][] names = {{"a", "b"}, {"c"}};
        System.out.println(names[0][1]);
        System.out.println(names[1].length);
    }

    static void copies() {
        int[] src = {1, 2, 3, 4, 5, 6};
        int[] dst = new int[6];
        System.arraycopy(src, 1, dst, 0, 4);
        System.out.println(sum(dst));
        System.arraycopy(src, 0, src, 2, 4);
        for (int i = 0; i < src.length; i++)
            System.out.print(String.valueOf(src[i]));
        System.out.println();
        Object[] objs = new Object[2];
        String[] strs = {"x", "y"};
        System.arraycopy(strs, 0, objs, 0, 2);
        System.out.println((String) objs[1]);
        try {
            System.arraycopy(src, 4, dst, 0, 5);
        } catch (ArrayIndexOutOfBoundsException e) {
            System.out.println("AIOOBE");
        }
    }

    static void types() {
        Object o = new int[1];
        System.out.println(o instanceof int[]);
        System.out.println(o instanceof Object[]);
        Object s = new String[1];
        System.out.println(s instanceof Object[]);
        System.out.println(s instanceof String[]);
        Object[] arr = (Object[]) s;
        System.out.println(arr.length);
        int[][] g = new int[2][2];
        Object og = g;
        System.out.println(og instanceof Object[]);
        System.out.println(og instanceof int[][]);
        System.out.println(o.getClass().getName());
        System.out.println(s.getClass().getName());
        System.out.println(og.getClass().getName());
        try {
            String[] bad = (String[]) new Object[1];
            System.out.println(bad.length);
        } catch (ClassCastException e) {
            System.out.println("CCE");
        }
    }

    public static void main(String[] args) {
        primitives();
        multi();
        copies();
        types();
        int[] big = new int[100000];
        big[99999] = 7;
        System.out.println(big[99999] + big.length);
    }
}
