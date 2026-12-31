using System.Windows;
using System.Windows.Media;

namespace CPUSim;

public sealed class SimulatorView : FrameworkElement
{
    public IntPtr Handle { get; set; }

    private static readonly Brush BackgroundBrush = Freeze(new SolidColorBrush(Color.FromRgb(17, 24, 32)));
    private static readonly Brush GridBrush = Freeze(new SolidColorBrush(Color.FromRgb(31, 43, 55)));
    private static readonly Brush WireBrush = Freeze(new SolidColorBrush(Color.FromRgb(107, 133, 151)));
    private static readonly Brush[] GateBrushes =
    {
        Brushes.DodgerBlue, Brushes.MediumSeaGreen, Brushes.MediumPurple,
        Brushes.DarkOrange, Brushes.Goldenrod, Brushes.IndianRed,
        Brushes.SlateBlue, Brushes.Teal, Brushes.CadetBlue, Brushes.Gray
    };
    private static readonly Pen GridPen = MakePen(GridBrush, 1);
    private static readonly Pen WirePen = MakePen(WireBrush, 2);
    private static readonly Pen ActiveGatePen = MakePen(Brushes.White, 1.5);
    private static readonly Pen InactiveGatePen = MakePen(Brushes.Gray, 1.5);

    private static Brush Freeze(Brush brush)
    {
        if (brush.CanFreeze) brush.Freeze();
        return brush;
    }

    private static Pen MakePen(Brush brush, double thickness)
    {
        var pen = new Pen(brush, thickness);
        if (pen.CanFreeze) pen.Freeze();
        return pen;
    }

    public SimulatorView()
    {
        SnapsToDevicePixels = true;
        UseLayoutRounding = true;
    }

    protected override void OnRender(DrawingContext dc)
    {
        base.OnRender(dc);
        dc.DrawRectangle(BackgroundBrush, null, new Rect(RenderSize));

        // The UI thread captures a detached snapshot after each state change.
        // Resizing and WPF redraws therefore never inspect or mutate live CsSim.
        if (Handle == IntPtr.Zero) return;

        for (double x = 0; x < RenderSize.Width; x += 24)
            dc.DrawLine(GridPen, new Point(x, 0), new Point(x, RenderSize.Height));
        for (double y = 0; y < RenderSize.Height; y += 24)
            dc.DrawLine(GridPen, new Point(0, y), new Point(RenderSize.Width, y));

        int gateCount = Native.cpusim_gate_count(Handle);
        int wireCount = Native.cpusim_wire_count(Handle);
        var points = new Point[gateCount];

        for (int i = 0; i < gateCount; i++)
        {
            Native.cpusim_gate(Handle, i, out int x, out int y, out _, out _);
            points[i] = new Point(80 + x * 2, 70 + y * 2);
        }

        for (int i = 0; i < wireCount; i++)
        {
            if (Native.cpusim_wire(Handle, i, out int from, out int to, out _) != 0 &&
                from >= 0 && from < gateCount && to >= 0 && to < gateCount)
                dc.DrawLine(WirePen, points[from], points[to]);
        }

        double pixelsPerDip = VisualTreeHelper.GetDpi(this).PixelsPerDip;
        for (int i = 0; i < gateCount; i++)
        {
            Native.cpusim_gate(Handle, i, out _, out _, out int type, out int value);
            Brush fill = GateBrushes[Math.Clamp(type, 0, GateBrushes.Length - 1)];
            dc.DrawRoundedRectangle(fill, value != 0 ? ActiveGatePen : InactiveGatePen,
                new Rect(points[i].X - 20, points[i].Y - 13, 40, 26), 6, 6);

            var label = new FormattedText(type.ToString(System.Globalization.CultureInfo.InvariantCulture),
                System.Globalization.CultureInfo.InvariantCulture, FlowDirection.LeftToRight,
                new Typeface("Segoe UI"), 11, Brushes.White, pixelsPerDip);
            dc.DrawText(label, new Point(points[i].X - label.Width / 2, points[i].Y - label.Height / 2));
        }
    }
}
