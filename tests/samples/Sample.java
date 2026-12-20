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

    public static int sum(int a, int b) {
        return Math.max(a, b) + Math.min(a, b);
    }

    public static int dispatch(int op, int x) {
        try {
            switch (op) {
                case 0:
                    return x + 1;
                case 1:
                    return x - 1;
                case 2:
                    return x * 2;
                default:
                    return x;
            }
        } catch (RuntimeException e) {
            return -1;
        }
    }
}
