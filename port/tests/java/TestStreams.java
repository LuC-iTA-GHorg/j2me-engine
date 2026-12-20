// java.io: ByteArray streams, DataOutputStream / DataInputStream round trip, end of stream and bad ranges.
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.EOFException;
import java.io.IOException;

public class TestStreams {
    static void roundTrip() throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        DataOutputStream out = new DataOutputStream(bytes);
        out.writeBoolean(true);
        out.writeByte(-3);
        out.writeShort(-12345);
        out.writeChar(0xE9);
        out.writeInt(0x89ABCDEF);
        out.writeUTF("caf\u00e9 \u20ac\u0000!");
        out.write(new byte[] {7, 8, 9});
        out.close();
        byte[] b = bytes.toByteArray();
        System.out.println(b.length);
        DataInputStream in = new DataInputStream(new ByteArrayInputStream(b));
        System.out.println(in.readBoolean());
        System.out.println(in.readByte());
        System.out.println(in.readShort());
        System.out.println(in.readChar());
        System.out.println(in.readInt());
        String s = in.readUTF();
        System.out.println(s.length());
        System.out.println((int) s.charAt(6));
        System.out.println(in.readUnsignedByte());
        System.out.println(in.skipBytes(5));
        try {
            in.readByte();
        } catch (EOFException e) {
            System.out.println("EOF");
        }
        in.close();
    }

    static void endOfStream() throws IOException {
        ByteArrayInputStream in = new ByteArrayInputStream(new byte[] {1, 2, 3});
        byte[] buf = new byte[8];
        System.out.println(in.read(buf, 0, 8));
        System.out.println(in.read());
        System.out.println(in.read(buf, 0, 8));
        System.out.println(in.read(buf, 0, 0));
    }

    static void badRanges() throws IOException {
        DataOutputStream out = new DataOutputStream(new ByteArrayOutputStream());
        try {
            out.write(new byte[4], 2, 10);
            System.out.println("written");
        } catch (IndexOutOfBoundsException e) {
            System.out.println("IOOBE write");
        }
        try {
            new ByteArrayInputStream(new byte[4]).read(new byte[4], -1, 2);
        } catch (IndexOutOfBoundsException e) {
            System.out.println("IOOBE read");
        }
    }

    public static void main(String[] args) throws IOException {
        roundTrip();
        endOfStream();
        badRanges();
    }
}
