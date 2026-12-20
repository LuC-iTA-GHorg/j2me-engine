// Record stores: errors, records, a game-style save with DataOutputStream, persistence across two runs.
// The first run writes, the second run reads what the first one left (run-device-tests.ps1 runs it twice).
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import javax.microedition.rms.InvalidRecordIDException;
import javax.microedition.rms.RecordStore;
import javax.microedition.rms.RecordStoreException;
import javax.microedition.rms.RecordStoreNotFoundException;
import javax.microedition.rms.RecordStoreNotOpenException;

public class RmsTest {
    static void say(String label, int v) {
        StringBuffer sb = new StringBuffer();
        sb.append(label).append(": ").append(v);
        System.out.println(sb.toString());
    }

    static void say(String label, String v) {
        StringBuffer sb = new StringBuffer();
        sb.append(label).append(" ").append(v);
        System.out.println(sb.toString());
    }

    static String text(byte[] b) {
        return new String(b);
    }

    static void listStores() throws Exception {
        String[] names = RecordStore.listRecordStores();
        if (names == null) {
            System.out.println("stores: none");
            return;
        }
        for (int i = 0; i < names.length; i++)
            for (int j = i + 1; j < names.length; j++)
                if (names[j].compareTo(names[i]) < 0) {
                    String t = names[i];
                    names[i] = names[j];
                    names[j] = t;
                }
        for (int i = 0; i < names.length; i++)
            say("store", names[i]);
    }

    static void firstRun() throws Exception {
        try {
            RecordStore.openRecordStore("persist", false);
            System.out.println("unexpected: store exists");
        } catch (RecordStoreNotFoundException e) {
            System.out.println("first start: RecordStoreNotFoundException");
        }
        RecordStore rs = RecordStore.openRecordStore("persist", true);
        say("records", rs.getNumRecords());
        say("next id", rs.getNextRecordID());
        byte[] a = "alpha".getBytes();
        byte[] b = "bravo!".getBytes();
        byte[] c = "xxcharlie".getBytes();
        say("id a", rs.addRecord(a, 0, a.length));
        say("id b", rs.addRecord(b, 0, b.length));
        say("id c", rs.addRecord(c, 2, 7));
        say("empty id", rs.addRecord(null, 0, 0));
        System.out.println(rs.getRecord(4) == null ? "empty record: null" : "empty record: an array");
        say("records", rs.getNumRecords());
        say("next id", rs.getNextRecordID());
        System.out.println(text(rs.getRecord(2)));
        System.out.println(text(rs.getRecord(3)));
        say("size 3", rs.getRecordSize(3));
        byte[] buf = new byte[10];
        say("copied", rs.getRecord(2, buf, 1));
        say("buf[1]", buf[1]);
        rs.setRecord(2, "BRAVO-NEW".getBytes(), 0, 9);
        System.out.println(text(rs.getRecord(2)));
        rs.deleteRecord(1);
        say("records", rs.getNumRecords());
        say("next id", rs.getNextRecordID());
        try {
            rs.getRecord(1);
            System.out.println("unexpected: record 1 exists");
        } catch (InvalidRecordIDException e) {
            System.out.println("record 1: InvalidRecordIDException");
        }
        try {
            rs.addRecord(a, 3, 9);
            System.out.println("unexpected: range accepted");
        } catch (ArrayIndexOutOfBoundsException e) {
            System.out.println("add out of range: ArrayIndexOutOfBoundsException");
        }
        try {
            RecordStore.deleteRecordStore("persist");
            System.out.println("unexpected: deleted an open store");
        } catch (RecordStoreException e) {
            System.out.println("delete while open: RecordStoreException");
        }
        rs.closeRecordStore();
        try {
            rs.getNumRecords();
            System.out.println("unexpected: closed store works");
        } catch (Exception e) {
            System.out.println(e instanceof RecordStoreNotOpenException ? "closed: RecordStoreNotOpenException" : "unexpected exception");
        }
        try {
            RecordStore.openRecordStore("", true);
        } catch (IllegalArgumentException e) {
            System.out.println("empty name: IllegalArgumentException");
        }
        try {
            RecordStore.openRecordStore("123456789012345678901234567890123", true);
        } catch (IllegalArgumentException e) {
            System.out.println("long name: IllegalArgumentException");
        }
    }

    // The pattern of a game: delete the store, open it again, write one record holding a DataOutputStream.
    static void gameStyleSave(String name, int a, int b, boolean flag) throws Exception {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        DataOutputStream out = new DataOutputStream(bytes);
        out.writeInt(a);
        out.writeInt(b);
        out.writeBoolean(flag);
        out.writeUTF("Tower");
        byte[] data = bytes.toByteArray();
        try {
            RecordStore.deleteRecordStore(name);
        } catch (Exception e) {
            System.out.println("nothing to delete");
        }
        RecordStore rs = RecordStore.openRecordStore(name, true);
        say("save id", rs.addRecord(data, 0, data.length));
        rs.closeRecordStore();
    }

    static void gameStyleLoad(String name) throws Exception {
        RecordStore rs = RecordStore.openRecordStore(name, false);
        DataInputStream in = new DataInputStream(new ByteArrayInputStream(rs.getRecord(1)));
        rs.closeRecordStore();
        say("int a", in.readInt());
        say("int b", in.readInt());
        System.out.println(in.readBoolean() ? "flag: true" : "flag: false");
        System.out.println(in.readUTF());
    }

    static void secondRun() throws Exception {
        RecordStore rs = RecordStore.openRecordStore("persist", false);
        say("records", rs.getNumRecords());
        say("next id", rs.getNextRecordID());
        System.out.println(text(rs.getRecord(2)));
        System.out.println(text(rs.getRecord(3)));
        say("size 4", rs.getRecordSize(4));
        RecordStore again = RecordStore.openRecordStore("persist", false);
        again.addRecord("shared".getBytes(), 0, 6);
        say("seen by the first object", rs.getNumRecords());
        again.closeRecordStore();
        rs.closeRecordStore();
        gameStyleLoad("settings");
        gameStyleLoad("towermode");
        listStores();
        RecordStore.deleteRecordStore("persist");
        RecordStore.deleteRecordStore("settings");
        RecordStore.deleteRecordStore("towermode");
        listStores();
        try {
            RecordStore.deleteRecordStore("persist");
        } catch (RecordStoreNotFoundException e) {
            System.out.println("delete again: RecordStoreNotFoundException");
        }
    }

    public static void main(String[] args) throws Exception {
        boolean first = true;
        try {
            RecordStore probe = RecordStore.openRecordStore("persist", false);
            probe.closeRecordStore();
            first = false;
        } catch (RecordStoreNotFoundException e) {
        }
        if (first) {
            System.out.println("-- run 1");
            firstRun();
            gameStyleSave("settings", 7, -3, true);
            gameStyleSave("towermode", 1000000, 42, false);
            gameStyleSave("towermode", 123456789, 99, true);
            listStores();
        } else {
            System.out.println("-- run 2");
            secondRun();
        }
    }
}
