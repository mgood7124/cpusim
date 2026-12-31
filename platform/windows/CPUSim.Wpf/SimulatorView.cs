using System.Globalization;
using System.Windows;
using System.Windows.Media;

namespace CPUSim;

public sealed class SimulatorView : FrameworkElement
{
    public IntPtr Handle { get; set; }
    private readonly NativeGate[] gates = new NativeGate[256];
    private readonly NativeWire[] wires = new NativeWire[512];
    private readonly Point[] points = new Point[256];
    private readonly FormattedText?[] labels = new FormattedText?[10];

    private static readonly Brush BackgroundBrush = Freeze(new SolidColorBrush(Color.FromRgb(17, 24, 32)));
    private static readonly Brush GridBrush = Freeze(new SolidColorBrush(Color.FromRgb(31, 43, 55)));
    private static readonly Brush WireBrush = Freeze(new SolidColorBrush(Color.FromRgb(107, 133, 151)));
    private static readonly Brush[] GateBrushes = { Brushes.DodgerBlue, Brushes.MediumSeaGreen, Brushes.MediumPurple, Brushes.DarkOrange, Brushes.Goldenrod, Brushes.IndianRed, Brushes.SlateBlue, Brushes.Teal, Brushes.CadetBlue, Brushes.Gray };
    private static readonly Pen GridPen = MakePen(GridBrush, 1);
    private static readonly Pen WirePen = MakePen(WireBrush, 2);
    private static readonly Pen ActiveGatePen = MakePen(Brushes.White, 1.5);
    private static readonly Pen InactiveGatePen = MakePen(Brushes.Gray, 1.5);

    private static Brush Freeze(Brush brush) { if (brush.CanFreeze) brush.Freeze(); return brush; }
    private static Pen MakePen(Brush brush, double thickness) { var pen = new Pen(brush, thickness); if (pen.CanFreeze) pen.Freeze(); return pen; }

    public SimulatorView() { SnapsToDevicePixels = true; UseLayoutRounding = true; }

    protected override void OnRender(DrawingContext dc)
    {
        base.OnRender(dc);
        dc.DrawRectangle(BackgroundBrush, null, new Rect(RenderSize));
        if (Handle == IntPtr.Zero) return;

        for (double x = 0; x < RenderSize.Width; x += 24) dc.DrawLine(GridPen, new Point(x, 0), new Point(x, RenderSize.Height));
        for (double y = 0; y < RenderSize.Height; y += 24) dc.DrawLine(GridPen, new Point(0, y), new Point(RenderSize.Width, y));

        // One P/Invoke and one native lock yield a coherent frame. Buffers are reused across redraws.
        if (Native.cpusim_snapshot_copy(Handle, gates, gates.Length, wires, wires.Length, out int gateCount, out int wireCount, out _) == 0) return;
        for (int i = 0; i < gateCount; i++) points[i] = new Point(80 + gates[i].X * 2, 70 + gates[i].Y * 2);
        for (int i = 0; i < wireCount; i++)
        {
            int from = wires[i].From, to = wires[i].To;
            if (from >= 0 && from < gateCount && to >= 0 && to < gateCount) dc.DrawLine(WirePen, points[from], points[to]);
        }

        double pixelsPerDip = VisualTreeHelper.GetDpi(this).PixelsPerDip;
        for (int i = 0; i < gateCount; i++)
        {
            int type = gates[i].Type, brushIndex = Math.Clamp(type, 0, GateBrushes.Length - 1);
            dc.DrawRoundedRectangle(GateBrushes[brushIndex], gates[i].Value != 0 ? ActiveGatePen : InactiveGatePen, new Rect(points[i].X - 20, points[i].Y - 13, 40, 26), 6, 6);
            FormattedText label = labels[brushIndex] ??= new FormattedText(brushIndex.ToString(CultureInfo.InvariantCulture), CultureInfo.InvariantCulture, FlowDirection.LeftToRight, new Typeface("Segoe UI"), 11, Brushes.White, pixelsPerDip);
            dc.DrawText(label, new Point(points[i].X - label.Width / 2, points[i].Y - label.Height / 2));
        }
    }
}
