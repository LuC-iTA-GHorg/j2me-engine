// MIDP 2.0 calls that some builds of the games make and the first games did not: Font.getFont(int),
// Graphics.fillTriangle, Canvas.getKeyName, StringBuffer.append(boolean), and Canvas.hasPointerEvents,
// true when the class overrides a pointer method (the rule of the engine). Expected values follow the MIDP 2.0 and
// CLDC 1.1 definitions; the pixels of a triangle follow the rule of the engine (a pixel is
// filled when its centre is inside, right and bottom edges excluded), and the key names are the engine's own.
import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Font;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;

public class MidpApiTest {
    static class Plain extends Canvas {
        protected void paint(Graphics g) {
        }
    }

    static class Touch extends Canvas {
        protected void paint(Graphics g) {
        }

        public void pointerReleased(int x, int y) {
        }
    }

    static void say(String label, boolean v) {
        StringBuffer sb = new StringBuffer();
        sb.append(label).append(": ").append(v);
        System.out.println(sb.toString());
    }

    static void fonts() {
        say("static text font is the default", Font.getFont(Font.FONT_STATIC_TEXT) == Font.getDefaultFont());
        say("input text font is the default", Font.getFont(Font.FONT_INPUT_TEXT) == Font.getDefaultFont());
        boolean thrown = false;
        try {
            Font.getFont(2);
        } catch (IllegalArgumentException e) {
            thrown = true;
        }
        say("font specifier 2 throws", thrown);
    }

    // Black pixels of each row of a 6x6 white image, after a black triangle.
    static String rows(int x1, int y1, int x2, int y2, int x3, int y3, int tx) {
        Image img = Image.createImage(6, 6);
        Graphics g = img.getGraphics();
        g.setColor(0);
        g.translate(tx, 0);
        g.fillTriangle(x1, y1, x2, y2, x3, y3);
        int[] p = new int[36];
        img.getRGB(p, 0, 6, 0, 0, 6, 6);
        StringBuffer sb = new StringBuffer();
        for (int y = 0; y < 6; y++) {
            sb.append(' ');
            for (int x = 0; x < 6; x++)
                sb.append((p[y * 6 + x] & 0xFFFFFF) == 0 ? '#' : '.');
        }
        return sb.toString();
    }

    static void line(String label, String text) {
        System.out.println(new StringBuffer().append(label).append(text).toString());
    }

    static void triangles() {
        line("triangle:", rows(0, 0, 4, 0, 0, 4, 0));
        line("other order:", rows(0, 4, 0, 0, 4, 0, 0));
        line("translated:", rows(0, 0, 4, 0, 0, 4, 1));
        line("flat:", rows(0, 2, 5, 2, 3, 2, 0));
    }

    static void keys() {
        Canvas c = new Plain();
        StringBuffer sb = new StringBuffer();
        sb.append(c.getKeyName(Canvas.KEY_NUM5)).append(' ').append(c.getKeyName(Canvas.KEY_STAR)).append(' ');
        sb.append(c.getKeyName(Canvas.KEY_POUND)).append(' ').append(c.getKeyName(c.getKeyCode(Canvas.UP))).append(' ');
        line("key names: ", sb.append(c.getKeyName(c.getKeyCode(Canvas.FIRE))).toString());
        boolean thrown = false;
        try {
            c.getKeyName(1000);
        } catch (IllegalArgumentException e) {
            thrown = true;
        }
        say("key code 1000 throws", thrown);
        Canvas t = new Touch();
        say("plain canvas has pointer events", c.hasPointerEvents() || c.hasPointerMotionEvents());
        say("touch canvas has pointer events", t.hasPointerEvents() && t.hasPointerMotionEvents());
    }

    static void lang() {
        StringBuffer sb = new StringBuffer();
        sb.append(true).append(' ').append(false);
        line("append boolean: ", sb.toString());
    }

    public static void main(String[] args) {
        fonts();
        triangles();
        keys();
        lang();
    }
}
