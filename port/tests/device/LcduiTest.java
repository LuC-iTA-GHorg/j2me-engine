// lcdui on mutable images (no window): Font metrics, the translation and clip of Graphics, anchors, drawRegion with
// the eight Sprite transforms and getRGB. Every value is a MIDP 2.0 rule: charWidth(c) == stringWidth("" + c),
// clip coordinates relative to the translation, an image drawn with its anchor point at (x, y), a region drawn
// turned as the transform says.
import javax.microedition.lcdui.Font;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;

public class LcduiTest {
    static void say(String label, int v) {
        StringBuffer sb = new StringBuffer();
        sb.append(label).append(": ").append(v);
        System.out.println(sb.toString());
    }

    static void say(String label, boolean v) {
        StringBuffer sb = new StringBuffer();
        sb.append(label).append(": ").append(v ? "true" : "false");
        System.out.println(sb.toString());
    }

    static int pixel(Image img, int x, int y) {
        int[] p = new int[1];
        img.getRGB(p, 0, 1, x, y, 1, 1);
        return p[0] & 0xFFFFFF;
    }

    // charWidth of every printable ASCII character equals the width of the one-character string.
    static boolean charsMatch(Font f) {
        for (char c = 32; c < 127; c++) {
            if (f.charWidth(c) != f.stringWidth(String.valueOf(c)))
                return false;
        }
        return true;
    }

    static void fonts() {
        int[] faces = {Font.FACE_SYSTEM, Font.FACE_MONOSPACE, Font.FACE_PROPORTIONAL};
        String[] names = {"system", "monospace", "proportional"};
        for (int i = 0; i < faces.length; i++) {
            String label = new StringBuffer("charWidth = stringWidth, ").append(names[i]).toString();
            say(label, charsMatch(Font.getFont(faces[i], Font.STYLE_PLAIN, Font.SIZE_SMALL))
                && charsMatch(Font.getFont(faces[i], Font.STYLE_BOLD, Font.SIZE_MEDIUM)));
        }
        Font m = Font.getFont(Font.FACE_MONOSPACE, Font.STYLE_PLAIN, Font.SIZE_SMALL);
        say("monospace i = W", m.charWidth('i') == m.charWidth('W'));
    }

    static void clip() {
        Image img = Image.createImage(20, 20);
        Graphics g = img.getGraphics();
        g.translate(5, 6);
        g.setClip(1, 2, 3, 4);
        say("clip x", g.getClipX());
        say("clip y", g.getClipY());
        g.clipRect(2, 0, 10, 10);
        say("clipRect x", g.getClipX());
        say("clipRect w", g.getClipWidth());
        g.setColor(0xFF0000);
        g.fillRect(-10, -10, 40, 40);
        say("inside the clip", pixel(img, 7, 8));
        say("left of the clip", pixel(img, 6, 8));
        say("below the clip", pixel(img, 7, 12));
    }

    // A 2x3 source image: column x, row y has colour (x + 1) * 16 + (y + 1).
    static Image source() {
        Image src = Image.createImage(2, 3);
        Graphics g = src.getGraphics();
        for (int y = 0; y < 3; y++)
            for (int x = 0; x < 2; x++) {
                g.setColor((x + 1) * 16 + (y + 1));
                g.fillRect(x, y, 1, 1);
            }
        return src;
    }

    static void regions() {
        Image src = source();
        int[] transforms = {0, 5, 3, 6, 2, 7, 1, 4};
        for (int k = 0; k < transforms.length; k++) {
            Image dst = Image.createImage(8, 8);
            Graphics g = dst.getGraphics();
            g.drawRegion(src, 0, 0, 2, 3, transforms[k], 4, 4, Graphics.BOTTOM | Graphics.RIGHT);
            boolean turned = (transforms[k] & 4) != 0;
            int w = turned ? 3 : 2, h = turned ? 2 : 3;
            StringBuffer sb = new StringBuffer();
            sb.append("transform ").append(transforms[k]).append(":");
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                    sb.append(" ").append(pixel(dst, 4 - w + x, 4 - h + y));
            System.out.println(sb.toString());
        }
    }

    static void anchors() {
        Image src = source();
        Image dst = Image.createImage(10, 10);
        Graphics g = dst.getGraphics();
        g.drawImage(src, 5, 5, Graphics.HCENTER | Graphics.VCENTER);
        say("centred top left", pixel(dst, 4, 4));
        say("centred bottom right", pixel(dst, 5, 6));
        boolean thrown = false;
        try {
            g.drawImage(src, 0, 0, Graphics.BASELINE | Graphics.LEFT);
        } catch (IllegalArgumentException e) {
            thrown = true;
        }
        say("drawImage BASELINE throws", thrown);
    }

    public static void main(String[] args) {
        fonts();
        clip();
        regions();
        anchors();
    }
}
