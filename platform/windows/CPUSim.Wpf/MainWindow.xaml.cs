using Microsoft.Win32;
using System.Windows;

namespace CPUSim;

public partial class MainWindow : Window
{
    private readonly IntPtr sim;
    private SimulatorWorker? worker;
    private bool disposed;
    private int refreshQueued;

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
        worker = new SimulatorWorker(sim);
        worker.SnapshotReady += QueueSnapshotRefresh;
        worker.WorkerError += message =>
        {
            if (Dispatcher.HasShutdownStarted || Dispatcher.HasShutdownFinished) return;
            try
            {
                Dispatcher.BeginInvoke(() =>
                {
                    if (disposed) return;
                    StatusText.Text = message;
                    RunButton.Content = "Run";
                });
            }
            catch (InvalidOperationException) { }
        };
        RefreshSnapshot();

        // CI uses this switch to exercise real WPF/native startup and orderly
        // shutdown on a Windows runner, rather than treating compilation as
        // proof that the published executable can launch.
        if (Environment.GetCommandLineArgs().Contains("--smoke-test", StringComparer.OrdinalIgnoreCase))
        {
            var smokeExit = new System.Windows.Threading.DispatcherTimer
            {
                Interval = TimeSpan.FromSeconds(2)
            };
            smokeExit.Tick += (_, _) =>
            {
                smokeExit.Stop();
                Close();
            };
            smokeExit.Start();
        }
    }

    private void QueueSnapshotRefresh()
    {
        if (Dispatcher.HasShutdownStarted || Dispatcher.HasShutdownFinished) return;
        if (Interlocked.Exchange(ref refreshQueued, 1) != 0) return;
        try
        {
            Dispatcher.BeginInvoke(() =>
            {
                try { RefreshSnapshot(); }
                finally { Interlocked.Exchange(ref refreshQueued, 0); }
            });
        }
        catch (InvalidOperationException) { Interlocked.Exchange(ref refreshQueued, 0); }
    }

    private void RefreshSnapshot()
    {
        if (disposed || sim == IntPtr.Zero) return;
        Native.cpusim_memory(sim, out uint current, out uint peak, out uint limit);
        Simulator.InvalidateVisual();
        MetricsText.Text =
            $"Ticks: {Native.cpusim_ticks(sim)} | Gates: {Native.cpusim_gate_count(sim)} | " +
            $"Wires: {Native.cpusim_wire_count(sim)} | Memory: {current / 1048576.0:F1} / " +
            $"{limit / 1048576.0:F0} MiB (peak {peak / 1048576.0:F1} MiB)";
    }

    private async void Open_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog { Filter = "CPUSim project (*.cps)|*.cps|All files (*.*)|*.*" };
        if (dialog.ShowDialog() == true)
        {
            try
            {
                if (worker == null || !await worker.LoadAsync(dialog.FileName))
                    MessageBox.Show("Could not load project.", "CPUSim", MessageBoxButton.OK, MessageBoxImage.Warning);
                else StatusText.Text = dialog.FileName;
            }
            catch (Exception ex) { MessageBox.Show(ex.Message, "CPUSim", MessageBoxButton.OK, MessageBoxImage.Error); }
        }
    }

    private async void Save_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new SaveFileDialog { Filter = "CPUSim project (*.cps)|*.cps", DefaultExt = ".cps" };
        if (dialog.ShowDialog() == true)
        {
            try
            {
                if (worker == null || !await worker.SaveAsync(dialog.FileName))
                    MessageBox.Show("Could not save project.", "CPUSim", MessageBoxButton.OK, MessageBoxImage.Warning);
                else StatusText.Text = "Saved " + dialog.FileName;
            }
            catch (Exception ex) { MessageBox.Show(ex.Message, "CPUSim", MessageBoxButton.OK, MessageBoxImage.Error); }
        }
    }

    private void Step_Click(object sender, RoutedEventArgs e) => worker?.Step();

    private void Run_Click(object sender, RoutedEventArgs e)
    {
        bool start = RunButton.Content?.ToString() != "Pause";
        RunButton.Content = start ? "Pause" : "Run";
        worker?.SetRunning(start);
    }

    private void Reset_Click(object sender, RoutedEventArgs e)
    {
        RunButton.Content = "Run";
        worker?.Reset();
        StatusText.Text = "Simulation reset.";
    }

    protected override void OnClosed(EventArgs e)
    {
        if (!disposed && sim != IntPtr.Zero)
        {
            disposed = true;
            Simulator.Handle = IntPtr.Zero;
            worker?.Dispose();
            worker = null;
            Native.cpusim_destroy(sim);
        }
        base.OnClosed(e);
    }
}
