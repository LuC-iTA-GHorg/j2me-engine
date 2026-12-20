// String and StringBuffer behavior, literal interning, hash codes, parsing.
public class TestStrings {
    static final String GREETING = "hello";

    static String join(String a, String b) {
        StringBuffer sb = new StringBuffer();
        sb.append(a).append('|').append(b);
        return sb.toString();
    }

    static void basics() {
        String s = "  Tower of blocks  ";
        System.out.println(s.trim());
        System.out.println(s.length());
        System.out.println(s.charAt(2));
        System.out.println(s.indexOf('o'));
        System.out.println(s.indexOf('o', 5));
        System.out.println(s.indexOf("of"));
        System.out.println(s.indexOf("zz"));
        System.out.println(s.lastIndexOf('o'));
        System.out.println(s.substring(2, 7));
        System.out.println(s.trim().substring(6));
        System.out.println(s.trim().startsWith("Tow"));
        System.out.println(s.trim().endsWith("cks"));
        System.out.println(s.toUpperCase());
        System.out.println("ABCdef".toLowerCase());
        System.out.println("a-b-c".replace('-', '+'));
        System.out.println("abc".compareTo("abd"));
        System.out.println("Hello".equalsIgnoreCase("hELLO"));
        System.out.println("x".concat("yz"));
        char[] cs = "chars".toCharArray();
        cs[0] = 'C';
        System.out.println(new String(cs));
        System.out.println(new String(cs, 1, 3));
    }

    static void identity() {
        String a = "hello";
        String b = GREETING;
        String c = new String("hello");
        System.out.println(a == b);
        System.out.println(a == c);
        System.out.println(a.equals(c));
        System.out.println(c.intern() == a);
        System.out.println(join("x", "y") == "x|y");
        System.out.println(join("x", "y").equals("x|y"));
        System.out.println("hello".hashCode());
        System.out.println("".hashCode());
        System.out.println("The quick brown fox".hashCode());
    }

    static void buffers() {
        StringBuffer sb = new StringBuffer();
        for (int i = 0; i < 40; i++)
            sb.append(i % 10);
        System.out.println(sb.toString());
        System.out.println(sb.length());
        sb.setCharAt(0, '#');
        sb.deleteCharAt(1);
        sb.insert(0, '>');
        System.out.println(sb.toString());
        sb.setLength(5);
        System.out.println(sb.toString());
        sb.append(-12345).append(true).append((String) null).append(9876543210L);
        System.out.println(sb.toString());
        System.out.println(sb.reverse().toString());
    }

    // capacity() is what a fixed-size text field compares length() with (new StringBuffer(max))
    static void capacities() {
        int[] caps = {0, 1, 2, 7};
        for (int i = 0; i < caps.length; i++) {
            StringBuffer b = new StringBuffer(caps[i]);
            System.out.println(b.capacity());
            b.append("abc");
            System.out.println(b.capacity());
        }
        System.out.println(new StringBuffer().capacity());
        System.out.println(new StringBuffer("abc").capacity());
    }

    static void numbers() {
        System.out.println(Integer.parseInt("12345"));
        System.out.println(Integer.parseInt("-2147483648"));
        System.out.println(Integer.parseInt("+77"));
        System.out.println(Integer.toString(255, 16));
        System.out.println(String.valueOf(-42));
        System.out.println(String.valueOf('q'));
        String[] bad = {"", "12a", "2147483648", "-", null};
        for (int i = 0; i < bad.length; i++) {
            try {
                System.out.println(Integer.parseInt(bad[i]));
            } catch (NumberFormatException e) {
                System.out.println("NFE");
            }
        }
    }

    static void unicode() {
        String u = "café € 中";
        System.out.println(u);
        System.out.println(u.length());
        System.out.println((int) u.charAt(3));
        System.out.println(u.hashCode());
        byte[] b = "a\u0000b\u00e9".getBytes();
        System.out.println(b.length);
        System.out.println(b[2]);
    }

    static void outOfRange() {
        try {
            System.out.println("abc".charAt(3));
        } catch (StringIndexOutOfBoundsException e) {
            System.out.println("SIOOBE charAt");
        }
        try {
            System.out.println("abc".substring(2, 1));
        } catch (StringIndexOutOfBoundsException e) {
            System.out.println("SIOOBE substring");
        }
    }

    public static void main(String[] args) {
        basics();
        identity();
        buffers();
        capacities();
        numbers();
        unicode();
        outOfRange();
    }
}
