// java.util: Vector, Hashtable (Integer, String and custom keys with equals/hashCode), Random with a seed
// (the 48-bit LCG must give the same numbers as Java).
import java.util.Enumeration;
import java.util.Hashtable;
import java.util.Random;
import java.util.Vector;

public class TestCollections {
    static class Point {
        int x, y;

        Point(int x, int y) {
            this.x = x;
            this.y = y;
        }

        public boolean equals(Object o) {
            if (!(o instanceof Point))
                return false;
            Point p = (Point) o;
            return p.x == x && p.y == y;
        }

        public int hashCode() {
            return x * 31 + y;
        }
    }

    static void vectors() {
        Vector v = new Vector();
        for (int i = 0; i < 25; i++)
            v.addElement(new Integer(i * i));
        System.out.println(v.size());
        System.out.println(((Integer) v.elementAt(7)).intValue());
        v.removeElementAt(0);
        v.insertElementAt("first", 0);
        System.out.println((String) v.firstElement());
        System.out.println(v.indexOf(new Integer(16)));
        System.out.println(v.contains("first"));
        v.setElementAt("last", v.size() - 1);
        System.out.println((String) v.lastElement());
        v.removeElement("first");
        System.out.println(v.size());
        try {
            v.elementAt(100);
        } catch (ArrayIndexOutOfBoundsException e) {
            System.out.println("AIOOBE");
        }
        v.removeAllElements();
        System.out.println(v.isEmpty());
    }

    static void tables() {
        Hashtable h = new Hashtable();
        for (int i = 0; i < 300; i++)
            h.put(new Integer(i), String.valueOf(i * 3));
        System.out.println(h.size());
        System.out.println((String) h.get(new Integer(123)));
        System.out.println(h.get(new Integer(999)) == null);
        h.put("key", "value");
        System.out.println((String) h.get("key"));
        System.out.println((String) h.put("key", "other"));
        System.out.println((String) h.get("key"));
        h.put(new Point(3, 4), "p34");
        System.out.println((String) h.get(new Point(3, 4)));
        System.out.println(h.containsKey(new Point(4, 3)));
        for (int i = 0; i < 300; i += 2)
            h.remove(new Integer(i));
        System.out.println(h.size());
        System.out.println((String) h.get(new Integer(151)));
        System.out.println(h.get(new Integer(150)) == null);
        keys(h);
    }

    // The order of keys() differs from Java's: only what does not depend on it is printed.
    static void keys(Hashtable h) {
        int count = 0, hashes = 0;
        Enumeration e = h.keys();
        while (e.hasMoreElements()) {
            Object k = e.nextElement();
            count++;
            if (!(k instanceof Point))
                hashes += k.hashCode();
        }
        System.out.println(count);
        System.out.println(hashes);
        System.out.println(new Hashtable().keys().hasMoreElements());
        try {
            e.nextElement();
        } catch (java.util.NoSuchElementException x) {
            System.out.println("NSEE");
        }
    }

    static void randoms() {
        Random r = new Random(42);
        for (int i = 0; i < 5; i++)
            System.out.println(r.nextInt());
        Random r2 = new Random(-7);
        for (int i = 0; i < 5; i++)
            System.out.println(r2.nextInt(100));
        System.out.println(r2.nextInt(64));
        System.out.println(r2.nextLong());
        Random r3 = new Random(0);
        int acc = 0;
        for (int i = 0; i < 1000; i++)
            acc += r3.nextInt() >>> 28;
        System.out.println(acc);
        // a bound above 2^30 that is not a power of two: Java draws again when bits - val + (n - 1) overflows
        Random r4 = new Random(99);
        long sum = 0;
        for (int i = 0; i < 200; i++)
            sum += r4.nextInt(1500000001);
        System.out.println(sum);
        System.out.println(r4.nextInt());
    }

    public static void main(String[] args) {
        vectors();
        tables();
        randoms();
    }
}
