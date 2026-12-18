// Exceptions: catch by class and superclass, nested handlers, finally (javac copies it, with "any" handlers),
// rethrow across frames, runtime exceptions raised by the VM, custom exception classes.
public class TestExceptions {
    static class GameError extends Exception {
        int code;

        GameError(String msg, int code) {
            super(msg);
            this.code = code;
        }
    }

    static class Detail extends GameError {
        Detail(int code) {
            super("detail", code);
        }
    }

    static int depth(int n) throws GameError {
        if (n == 0)
            throw new Detail(42);
        return depth(n - 1) + 1;
    }

    static String trace = "";

    static void log(String s) {
        StringBuffer b = new StringBuffer(trace);
        b.append(s).append(';');
        trace = b.toString();
    }

    static int withFinally(int mode) {
        try {
            log("try");
            if (mode == 1)
                throw new IllegalStateException("one");
            if (mode == 2)
                return 2;
            log("end");
        } catch (IllegalStateException e) {
            log("catch");
            return 10;
        } finally {
            log("finally");
        }
        return 0;
    }

    static void vmExceptions() {
        Object o = null;
        int[] a = new int[3];
        Object[] objs = new String[2];
        for (int k = 0; k < 6; k++) {
            try {
                if (k == 0)
                    System.out.println(o.hashCode());
                if (k == 1)
                    a[3] = 1;
                if (k == 2)
                    objs[0] = new Integer(1);
                if (k == 3)
                    System.out.println(((String) (Object) new StringBuffer()).length());
                if (k == 4)
                    a = new int[-1];
                if (k == 5)
                    System.out.println(a[0] / a[1]);
            } catch (NullPointerException e) {
                System.out.println("NPE");
            } catch (ArrayIndexOutOfBoundsException e) {
                System.out.println(e.getMessage());
            } catch (ArrayStoreException e) {
                System.out.println("ASE");
            } catch (ClassCastException e) {
                System.out.println("CCE");
            } catch (RuntimeException e) {
                System.out.println(e.getClass().getName());
            }
        }
    }

    public static void main(String[] args) {
        try {
            System.out.println(depth(5));
        } catch (Detail e) {
            System.out.println("Detail");
            System.out.println(e.code);
        } catch (GameError e) {
            System.out.println("GameError");
        }
        try {
            depth(3);
        } catch (Exception e) {
            System.out.println(e.getMessage());
            System.out.println(e instanceof GameError);
            System.out.println(e.getClass().getName());
        }
        for (int m = 0; m < 3; m++) {
            trace = "";
            int r = withFinally(m);
            System.out.println(trace);
            System.out.println(r);
        }
        vmExceptions();
        try {
            try {
                throw new RuntimeException("inner");
            } catch (RuntimeException e) {
                throw new IllegalArgumentException(e.getMessage());
            }
        } catch (IllegalArgumentException e) {
            System.out.println(e.toString());
        }
        Object lock = new Object();
        synchronized (lock) {
            System.out.println("synchronized");
        }
    }
}
