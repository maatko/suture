public class Sample {
    public static int add(int a, int b) {
        return a + b;
    }

    public long mul(long a, long b) {
        return a * b;
    }

    public void greet() {
        System.out.println("hello from suture");
    }

    public static int clamp(int value) {
        if (value < 0) {
            return 0;
        }
        return value;
    }
}
