using Microsoft.Win32;
using System.Windows;
using System.Windows.Threading;

namespace CPUSim;

public partial class MainWindow : Window
{
    private readonly IntPtr sim;
    private readonly DispatcherTimer timer = new() { Interval = TimeSpan.FromMilliseconds(16) };
    private bool disposed;

    public MainWindow()
    {
        InitializeComponent();
        sim = Native.cpusim_create();
        if (sim == IntPtr.Zero)
        {
            MessageBox.Show("Could not allocate simulator state.", "CPUSim", MessageBoxButton.OK, MessageBoxImage.Error);
            Close();
            return;
        }

        Simulator.Handle = sim;
        timer.Tick += (_, _) =>
        {
            // Keep simulation mutation and snapshot capture serialized on the
            // dispatcher. Rendering only reads the detached snapshot.
            if (Native.cpusim_step(sim) == 0)
            {
                timer.Stop();
                RunButton.Content = "Run";
                StatusText.Text = "Simulation stopped.";
            }
            RefreshSnapshot();
        };
        RefreshSnapshot();
    }

    private void RefreshSnapshot()
    {
        if (disposed || sim == IntPtr.Zero) return;
        if (Native.cpusim_capture(sim) == 0)
        {
            timer.Stop();
            RunButton.Content = "Run";
            StatusText.Text = "Snapshot capture failed; simulation paused.";
            return;
        }

        Native.cpusim_memory(sim, out uint current, out uint peak, out uint limit);
        Simulator.InvalidateVisual();
        MetricsText.Text =
            $"Ticks: {Native.cpusim_ticks(sim)} | Gates: {Native.cpusim_gate_count(sim)} | " +
            $"Wires: {Native.cpusim_wire_count(sim)} | Memory: {current / 1048576.0:F1} / " +
            $"{limit / 1048576.0:F0} MiB (peak {peak / 1048576.0:F1} MiB)";
    }

    private void Open_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog { Filter = "CPUSim project (*.cps)|*.cps|All files (*.*)|*.*" };
        if (dialog.ShowDialog() == true)
        {
            if (Native.cpusim_load(sim, dialog.FileName) == 0)
                MessageBox.Show("Could not load project.", "CPUSim", MessageBoxButton.OK, MessageBoxImage.Warning);
            else
            {
                StatusText.Text = dialog.FileName;
                RefreshSnapshot();
            }
        }
    }

    private void Save_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new SaveFileDialog { Filter = "CPUSim project (*.cps)|*.cps", DefaultExt = ".cps" };
        if (dialog.ShowDialog() == true)
        {
            if (Native.cpusim_save(sim, dialog.FileName) == 0)
                MessageBox.Show("Could not save project.", "CPUSim", MessageBoxButton.OK, MessageBoxImage.Warning);
            else StatusText.Text = "Saved " + dialog.FileName;
        }
    }

    private void Step_Click(object sender, RoutedEventArgs e)
    {
        if (Native.cpusim_step(sim) == 0) StatusText.Text = "Simulation stopped.";
        RefreshSnapshot();
    }

    private void Run_Click(object sender, RoutedEventArgs e)
    {
        if (timer.IsEnabled)
        {
            timer.Stop();
            RunButton.Content = "Run";
        }
        else
        {
            timer.Start();
            RunButton.Content = "Pause";
        }
    }

    private void Reset_Click(object sender, RoutedEventArgs e)
    {
        timer.Stop();
        RunButton.Content = "Run";
        Native.cpusim_reset(sim);
        StatusText.Text = "Simulation reset.";
        RefreshSnapshot();
    }

    protected override void OnClosed(EventArgs e)
    {
        timer.Stop();
        if (!disposed && sim != IntPtr.Zero)
        {
            disposed = true;
            Simulator.Handle = IntPtr.Zero;
            Native.cpusim_destroy(sim);
        }
        base.OnClosed(e);
    }
}
