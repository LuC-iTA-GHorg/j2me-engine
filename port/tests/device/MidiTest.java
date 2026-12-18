// MMAPI with a MIDI file built here (no game data): states, events delivered on the game thread, restart from
// the listener like a game does, loop counts, stop and resume, volume control, errors.
import java.io.ByteArrayInputStream;
import javax.microedition.media.Manager;
import javax.microedition.media.MediaException;
import javax.microedition.media.Player;
import javax.microedition.media.PlayerListener;
import javax.microedition.media.control.VolumeControl;

public class MidiTest implements PlayerListener {
    static int events;
    static int restarts;
    static boolean sleeping;
    static boolean outsideSleep;

    static void say(String label, String v) {
        StringBuffer sb = new StringBuffer();
        sb.append(label).append(": ").append(v);
        System.out.println(sb.toString());
    }

    static void say(String label, long v) {
        StringBuffer sb = new StringBuffer();
        sb.append(label).append(": ").append(v);
        System.out.println(sb.toString());
    }

    static void say(String label, boolean v) {
        say(label, v ? "true" : "false");
    }

    // One note, 0.5 s long at 120 bpm (480 ticks per quarter note): the track ends at tick 480.
    static byte[] song() {
        int[] t = {
            0x4D, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xE0,
            0x4D, 0x54, 0x72, 0x6B, 0, 0, 0, 16,
            0x00, 0xC0, 0x00,
            0x00, 0x90, 0x3C, 0x64,
            0x78, 0x80, 0x3C, 0x00,
            0x82, 0x68, 0xFF, 0x2F, 0x00
        };
        byte[] b = new byte[t.length];
        for (int i = 0; i < t.length; i++)
            b[i] = (byte) t[i];
        return b;
    }

    public void playerUpdate(Player p, String event, Object data) {
        if (!sleeping)
            outsideSleep = true;
        events++;
        say("event", event);
        if (event == "endOfMedia" && restarts > 0) {
            restarts--;
            try {
                p.start();
            } catch (Exception e) {
                System.out.println("restart failed");
            }
        }
    }

    static void waitEvents(int count) throws Exception {
        sleeping = true;
        for (int i = 0; i < 400 && events < count; i++)
            Thread.sleep(10);
        sleeping = false;
    }

    static void nap(int ms) throws Exception {
        sleeping = true;
        Thread.sleep(ms);
        sleeping = false;
    }

    static Player create() throws Exception {
        return Manager.createPlayer(new ByteArrayInputStream(song()), "audio/midi");
    }

    static void errors() throws Exception {
        try {
            Manager.createPlayer(new ByteArrayInputStream(song()), "audio/mpeg");
            System.out.println("unexpected: mpeg accepted");
        } catch (MediaException e) {
            System.out.println("audio/mpeg: MediaException");
        }
        try {
            Manager.createPlayer(new ByteArrayInputStream(new byte[] {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14}), "audio/midi");
            System.out.println("unexpected: garbage accepted");
        } catch (MediaException e) {
            System.out.println("garbage: MediaException");
        }
        Player p = create();
        try {
            p.setLoopCount(0);
        } catch (IllegalArgumentException e) {
            System.out.println("loop count 0: IllegalArgumentException");
        }
        try {
            p.getControl("VolumeControl");
        } catch (IllegalStateException e) {
            System.out.println("control before realize: IllegalStateException");
        }
        p.close();
        try {
            p.start();
        } catch (IllegalStateException e) {
            System.out.println("start after close: IllegalStateException");
        }
        p.close();
    }

    static void playOnce(Player p) throws Exception {
        System.out.println("-- play once");
        long t0 = System.currentTimeMillis();
        p.start();
        say("started", p.getState());
        waitEvents(2);
        long took = System.currentTimeMillis() - t0;
        say("ended in time", took >= 450 && took <= 1500);
        say("after end", p.getState());
        say("media time at the end", p.getMediaTime());
    }

    static void passes(Player p) throws Exception {
        System.out.println("-- restart from the listener, twice");
        events = 0;
        restarts = 2;
        p.start();
        waitEvents(6);
        say("after restarts", p.getState());

        System.out.println("-- three passes");
        events = 0;
        p.setLoopCount(3);
        long t0 = System.currentTimeMillis();
        p.start();
        waitEvents(2);
        long took = System.currentTimeMillis() - t0;
        say("three passes in time", took >= 1400 && took <= 2500);
        p.setLoopCount(1);
    }

    static void stopAndResume(Player p) throws Exception {
        System.out.println("-- stop and resume");
        events = 0;
        p.setMediaTime(0);
        p.start();
        nap(200);
        p.stop();
        say("stopped", p.getState());
        long mid = p.getMediaTime();
        say("held in the middle", mid > 100000 && mid < 450000);
        nap(100);
        say("time held", p.getMediaTime() == mid);
        p.start();
        waitEvents(4);
        say("resumed and ended", p.getState());
    }

    public static void main(String[] args) throws Exception {
        MidiTest listener = new MidiTest();
        errors();
        events = 0;

        Player p = create();
        say("created", p.getState());
        say("duration us", p.getDuration());
        say("content type", p.getContentType());
        p.realize();
        say("realized", p.getState());
        p.prefetch();
        say("prefetched", p.getState());
        VolumeControl vc = (VolumeControl) p.getControl("VolumeControl");
        say("volume control", vc != null);
        say("set level 50", vc.setLevel(50));
        say("set level 150", vc.setLevel(150));
        say("set level -5", vc.setLevel(-5));
        vc.setLevel(50);
        p.addPlayerListener(listener);

        playOnce(p);
        passes(p);
        stopAndResume(p);

        System.out.println("-- close");
        events = 0;
        p.close();
        say("closed", p.getState());
        waitEvents(1);
        say("callbacks only inside sleep", !outsideSleep);
    }
}
