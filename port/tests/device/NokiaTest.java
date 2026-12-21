// Nokia UI API DirectGraphics.drawImage and the M3G constructors that games call outside a loaded file
// (Image2D(format, width, height), Texture2D(Image2D)), on mutable images (no window). Expected values follow the
// definitions of the APIs: a horizontal flip mirrors the columns, a vertical flip the rows, ROTATE_90 turns the
// image 90 degrees counter-clockwise; DirectGraphics shares the translation of its Graphics; a texture image must
// have sides that are powers of two.
import com.nokia.mid.ui.DirectGraphics;
import com.nokia.mid.ui.DirectUtils;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;
import javax.microedition.m3g.Image2D;
import javax.microedition.m3g.Texture2D;

public class NokiaTest {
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

    static void manipulations() {
        Image src = source();
        int[] m = {0, DirectGraphics.FLIP_HORIZONTAL, DirectGraphics.FLIP_VERTICAL,
            DirectGraphics.FLIP_HORIZONTAL | DirectGraphics.FLIP_VERTICAL, DirectGraphics.ROTATE_90,
            DirectGraphics.ROTATE_180, DirectGraphics.ROTATE_270};
        String[] names = {"none", "flip h", "flip v", "flip h v", "rotate 90", "rotate 180", "rotate 270"};
        for (int k = 0; k < m.length; k++) {
            Image dst = Image.createImage(8, 8);
            DirectGraphics dg = DirectUtils.getDirectGraphics(dst.getGraphics());
            dg.drawImage(src, 0, 0, Graphics.TOP | Graphics.LEFT, m[k]);
            boolean turned = m[k] == DirectGraphics.ROTATE_90 || m[k] == DirectGraphics.ROTATE_270;
            int w = turned ? 3 : 2, h = turned ? 2 : 3;
            StringBuffer sb = new StringBuffer();
            sb.append(names[k]).append(":");
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                    sb.append(" ").append(pixel(dst, x, y));
            System.out.println(sb.toString());
        }
    }

    static void shared() {
        Image dst = Image.createImage(8, 8);
        Graphics g = dst.getGraphics();
        g.translate(1, 1);
        DirectUtils.getDirectGraphics(g).drawImage(source(), 0, 0, Graphics.TOP | Graphics.LEFT, 0);
        say("translation shared", pixel(dst, 1, 1) == 17 && pixel(dst, 0, 0) == 0xFFFFFF);
        boolean thrown = false;
        try {
            DirectUtils.getDirectGraphics(g).drawImage(source(), 0, 0, Graphics.TOP | Graphics.LEFT, 45);
        } catch (IllegalArgumentException e) {
            thrown = true;
        }
        say("manipulation 45 throws", thrown);
    }

    static void m3g() {
        Texture2D t = new Texture2D(new Image2D(Image2D.RGB, 256, 256));
        say("texture 256x256", t != null);
        boolean size = false, pot = false, nul = false;
        try {
            new Image2D(Image2D.RGB, 0, 4);
        } catch (IllegalArgumentException e) {
            size = true;
        }
        try {
            new Texture2D(new Image2D(Image2D.RGBA, 3, 4));
        } catch (IllegalArgumentException e) {
            pot = true;
        }
        try {
            new Texture2D(null);
        } catch (NullPointerException e) {
            nul = true;
        }
        say("image width 0 throws", size);
        say("texture 3x4 throws", pot);
        say("texture null throws", nul);
    }

    public static void main(String[] args) {
        manipulations();
        shared();
        m3g();
    }
}
