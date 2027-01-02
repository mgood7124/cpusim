using System.Globalization;
using System.Windows;
using System.Windows.Input;
using System.Windows.Media;
using System.Collections.Generic;

namespace CPUSim;

public sealed class SimulatorView : FrameworkElement
{
    public IntPtr Handle { get; set; }
    private readonly NativeGate[] gates = new NativeGate[256];
    private readonly NativeWire[] wires = new NativeWire[512];
    private readonly Point[] points = new Point[256];
    private readonly FormattedText?[] labels = new FormattedText?[10];
    private double zoom = 1.0, panX, panY;
    private bool dragging, pendingSelection, selecting;
    private Point lastPointer, selectionStart, selectionCurrent;
    private readonly HashSet<int> selected = new();
    public event Action<int[]>? SelectionChanged;
    public int[] SelectedGates => selected.OrderBy(i => i).ToArray();
    public Point GatePositionAtViewportCenter => new(((ActualWidth*0.5-panX)/zoom-80)/2,((ActualHeight*0.5-panY)/zoom-70)/2);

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

    public SimulatorView()
    {
        SnapsToDevicePixels = true;
        UseLayoutRounding = true;
        Focusable = true;
        Cursor = Cursors.Arrow;
    }

    protected override void OnRender(DrawingContext dc)
    {
        base.OnRender(dc);
        dc.DrawRectangle(BackgroundBrush, null, new Rect(RenderSize));
        if (Handle == IntPtr.Zero) return;

        // Keep the reference grid fixed to the viewport while the circuit pans and zooms.
        for (double x = 0; x < RenderSize.Width; x += 24) dc.DrawLine(GridPen, new Point(x, 0), new Point(x, RenderSize.Height));
        for (double y = 0; y < RenderSize.Height; y += 24) dc.DrawLine(GridPen, new Point(0, y), new Point(RenderSize.Width, y));

        if (Native.cpusim_snapshot_copy(Handle, gates, gates.Length, wires, wires.Length, out int gateCount, out int wireCount, out _) == 0) return;
        for (int i = 0; i < gateCount; i++) points[i] = new Point(80 + gates[i].X * 2, 70 + gates[i].Y * 2);

        dc.PushTransform(new MatrixTransform(new Matrix(zoom, 0, 0, zoom, panX, panY)));
        for (int i = 0; i < wireCount; i++)
        {
            int from = wires[i].From, to = wires[i].To;
            if (from >= 0 && from < gateCount && to >= 0 && to < gateCount) dc.DrawLine(WirePen, points[from], points[to]);
        }

        double pixelsPerDip = VisualTreeHelper.GetDpi(this).PixelsPerDip;
        for (int i = 0; i < gateCount; i++)
        {
            int brushIndex = Math.Clamp(gates[i].Type, 0, GateBrushes.Length - 1);
            Pen gatePen = selected.Contains(i) ? MakePen(Brushes.Gold, 3) : (gates[i].Value != 0 ? ActiveGatePen : InactiveGatePen);
            dc.DrawRoundedRectangle(GateBrushes[brushIndex], gatePen, new Rect(points[i].X - 20, points[i].Y - 13, 40, 26), 6, 6);
            FormattedText label = labels[brushIndex] ??= new FormattedText(brushIndex.ToString(CultureInfo.InvariantCulture), CultureInfo.InvariantCulture, FlowDirection.LeftToRight, new Typeface("Segoe UI"), 11, Brushes.White, pixelsPerDip);
            dc.DrawText(label, new Point(points[i].X - label.Width / 2, points[i].Y - label.Height / 2));
        }
        dc.Pop();
        if (selecting) { var box = new Rect(selectionStart, selectionCurrent); dc.DrawRectangle(new SolidColorBrush(Color.FromArgb(35,80,160,255)), MakePen(Brushes.DodgerBlue,1), box); }
    }

    protected override void OnMouseWheel(MouseWheelEventArgs e)
    {
        Point cursor = e.GetPosition(this);
        double next = Math.Clamp(zoom * (e.Delta > 0 ? 1.12 : 1.0 / 1.12), 0.25, 4.0);
        double ratio = next / zoom;
        panX = cursor.X - (cursor.X - panX) * ratio;
        panY = cursor.Y - (cursor.Y - panY) * ratio;
        zoom = next;
        InvalidateVisual();
        e.Handled = true;
    }

    protected override void OnMouseDown(MouseButtonEventArgs e)
    {
        Focus(); lastPointer=e.GetPosition(this);
        if(e.ChangedButton==MouseButton.Left){pendingSelection=true;selecting=false;selectionStart=selectionCurrent=lastPointer;Mouse.Capture(this);e.Handled=true;return;}
        if(e.ChangedButton==MouseButton.Middle||e.ChangedButton==MouseButton.Right){dragging=true;Mouse.Capture(this);Cursor=Cursors.ScrollAll;e.Handled=true;return;}
        base.OnMouseDown(e);
    }
    protected override void OnMouseMove(MouseEventArgs e)
    {
        Point current=e.GetPosition(this);
        if(pendingSelection){selectionCurrent=current;if(!selecting&&(current-selectionStart).Length>5)selecting=true;InvalidateVisual();e.Handled=true;return;}
        if(dragging){panX+=current.X-lastPointer.X;panY+=current.Y-lastPointer.Y;lastPointer=current;InvalidateVisual();e.Handled=true;return;}
        base.OnMouseMove(e);
    }
    protected override void OnMouseUp(MouseButtonEventArgs e)
    {
        if(pendingSelection&&e.ChangedButton==MouseButton.Left){
            Point end=e.GetPosition(this);
            if(Native.cpusim_snapshot_copy(Handle,gates,gates.Length,wires,wires.Length,out int gateCount,out _,out _)!=0){
                for(int i=0;i<gateCount;i++)points[i]=new Point(80+gates[i].X*2,70+gates[i].Y*2);
                if(selecting){
                    Point a=new((Math.Min(selectionStart.X,end.X)-panX)/zoom,(Math.Min(selectionStart.Y,end.Y)-panY)/zoom);
                    Point b=new((Math.Max(selectionStart.X,end.X)-panX)/zoom,(Math.Max(selectionStart.Y,end.Y)-panY)/zoom);
                    if((Keyboard.Modifiers&ModifierKeys.Control)==0)selected.Clear();
                    for(int i=0;i<gateCount;i++)if(points[i].X>=a.X&&points[i].X<=b.X&&points[i].Y>=a.Y&&points[i].Y<=b.Y)selected.Add(i);
                }else{
                    Point world=new((end.X-panX)/zoom,(end.Y-panY)/zoom);int nearest=-1;double distance=30;
                    for(int i=0;i<gateCount;i++){double d=(points[i]-world).Length;if(d<distance){distance=d;nearest=i;}}
                    if((Keyboard.Modifiers&ModifierKeys.Control)==0)selected.Clear();
                    if(nearest>=0){if((Keyboard.Modifiers&ModifierKeys.Control)!=0&&selected.Contains(nearest))selected.Remove(nearest);else selected.Add(nearest);}
                }
            }
            pendingSelection=false;selecting=false;Mouse.Capture(null);InvalidateVisual();SelectionChanged?.Invoke(SelectedGates);e.Handled=true;return;
        }
        if(dragging&&(e.ChangedButton==MouseButton.Middle||e.ChangedButton==MouseButton.Right)){dragging=false;Mouse.Capture(null);Cursor=Cursors.Arrow;e.Handled=true;return;}
        base.OnMouseUp(e);
    }

    protected override void OnLostMouseCapture(MouseEventArgs e)
    {
        dragging = false; pendingSelection = false; selecting = false;
        Cursor = Cursors.Arrow;
        base.OnLostMouseCapture(e);
    }
}
