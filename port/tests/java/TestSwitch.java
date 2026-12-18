// tableswitch (dense cases, negative ranges) and lookupswitch (sparse cases, extreme values), fall-through.
public class TestSwitch {
    static int dense(int v) {
        switch (v) {
        case -2: return 100;
        case -1: return 101;
        case 0: return 102;
        case 1:
        case 2: return 103;
        case 3: return 104;
        case 4: return 105;
        default: return -1;
        }
    }

    static int sparse(int v) {
        switch (v) {
        case Integer.MIN_VALUE: return 1;
        case -1000: return 2;
        case 7: return 3;
        case 4096: return 4;
        case 123456789: return 5;
        case Integer.MAX_VALUE: return 6;
        default: return 0;
        }
    }

    static String fall(int v) {
        StringBuffer b = new StringBuffer();
        switch (v) {
        case 1:
            b.append('a');
        case 2:
            b.append('b');
            break;
        case 3:
            b.append('c');
        default:
            b.append('d');
        }
        return b.toString();
    }

    static int state(int s, int key) {
        for (int step = 0; step < 4; step++) {
            switch (s) {
            case 0: s = key > 5 ? 2 : 1; break;
            case 1: s = 3; break;
            case 2: s = 0; key -= 3; break;
            default: return s * 10 + step;
            }
        }
        return -s;
    }

    public static void main(String[] args) {
        for (int v = -4; v <= 6; v++)
            System.out.println(dense(v));
        int[] probes = {Integer.MIN_VALUE, -1000, -999, 7, 8, 4096, 123456789, Integer.MAX_VALUE, 0};
        for (int i = 0; i < probes.length; i++)
            System.out.println(sparse(probes[i]));
        for (int v = 0; v <= 4; v++)
            System.out.println(fall(v));
        for (int k = 0; k < 10; k += 3)
            System.out.println(state(0, k));
        char c = 'x';
        switch (c) {
        case 'a': System.out.println("a"); break;
        case 'x': System.out.println("x"); break;
        default: System.out.println("?");
        }
    }
}
