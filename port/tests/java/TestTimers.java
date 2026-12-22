import java.util.Timer;
import java.util.TimerTask;

/** java.util.Timer: single and repeated tasks, their order, cancel, and the errors of schedule. */
public class TestTimers {
    static class Task extends TimerTask {
        final String name;
        final int limit;
        int runs;

        Task(String name, int limit) {
            this.name = name;
            this.limit = limit;
        }

        public void run() {
            say(name, String.valueOf(++runs));
            if (runs == limit) {
                say(name, cancel() ? "cancelled" : "not cancelled");
            }
        }
    }

    /** No string concatenation: javac makes StringBuilder calls, which CLDC does not have. */
    static void say(String who, String what) {
        System.out.println(who.concat(" ").concat(what));
    }

    static void refused(String what, Timer timer, TimerTask task, long delay, long period) {
        try {
            timer.schedule(task, delay, period);
            say(what, "accepted");
        } catch (IllegalArgumentException e) {
            say(what, "argument");
        } catch (IllegalStateException e) {
            say(what, "state");
        }
    }

    public static void main(String[] args) throws InterruptedException {
        Timer timer = new Timer();
        Task late = new Task("late", 0), early = new Task("early", 0), never = new Task("never", 0);
        timer.schedule(late, 120);
        timer.schedule(early, 40);
        timer.schedule(never, 80);
        say("never", never.cancel() ? "cancelled" : "not cancelled");
        say("never", never.cancel() ? "cancelled" : "not cancelled");
        waitFor(250);
        say("late", late.cancel() ? "cancelled" : "not cancelled");
        Task three = new Task("three", 3), rate = new Task("rate", 2);
        timer.schedule(three, 0, 20);
        waitFor(300);
        timer.scheduleAtFixedRate(rate, 10, 20);
        waitFor(300);
        refused("again", timer, three, 0, 10);
        refused("negative", timer, new Task("x", 0), -1, 10);
        refused("no period", timer, new Task("x", 0), 0, 0);
        timer.schedule(new Task("dropped", 0), 50);
        timer.cancel();
        waitFor(120);
        refused("cancelled", timer, new Task("x", 0), 0, 10);
    }

    static void waitFor(int ms) throws InterruptedException {
        for (int i = 0; i < ms; i += 10) {
            Thread.sleep(10);
        }
    }
}
