using System.Collections.Concurrent;

namespace CPUSim;

// The simulator has exactly one mutation owner. UI commands are queued and
// executed on this dedicated thread; WPF only reads the published snapshot.
internal sealed class SimulatorWorker : IDisposable
{
    private readonly IntPtr handle;
    private readonly BlockingCollection<Action> commands = new();
    private readonly AutoResetEvent wake = new(false);
    private readonly Thread thread;
    private volatile bool running;
    private volatile bool stopping;
    private bool disposed;

    public event Action? SnapshotReady;
    public event Action<string>? WorkerError;

    public SimulatorWorker(IntPtr nativeHandle)
    {
        handle = nativeHandle;
        thread = new Thread(Loop) { IsBackground = true, Name = "CPUSim worker" };
        thread.Start();
        Enqueue(() => Publish());
    }

    public void SetRunning(bool value) { Enqueue(() => { running = value; Publish(); }); }
    public void Step() { Enqueue(() => { running = false; Native.cpusim_step(handle); Publish(); }); }
    public void Reset() { Enqueue(() => { running = false; Native.cpusim_reset(handle); Publish(); }); }

    public Task<bool> LoadAsync(string path) => InvokeAsync(() =>
    {
        bool ok = Native.cpusim_load(handle, path) != 0;
        Publish();
        return ok;
    });

    public Task<bool> SaveAsync(string path) => InvokeAsync(() => Native.cpusim_save(handle, path) != 0);

    private void Enqueue(Action action)
    {
        if (stopping) return;
        try { commands.Add(action); wake.Set(); }
        catch (InvalidOperationException) { }
    }

    private Task<T> InvokeAsync<T>(Func<T> action)
    {
        var completion = new TaskCompletionSource<T>(TaskCreationOptions.RunContinuationsAsynchronously);
        Enqueue(() =>
        {
            try { completion.TrySetResult(action()); }
            catch (Exception ex) { completion.TrySetException(ex); }
        });
        return completion.Task;
    }

    private void Publish()
    {
        if (Native.cpusim_capture(handle) == 0)
        {
            running = false;
            WorkerError?.Invoke("Snapshot capture failed; simulation paused.");
        }
        else SnapshotReady?.Invoke();
    }

    private void Loop()
    {
        var clock = System.Diagnostics.Stopwatch.StartNew();
        long nextTick = clock.ElapsedMilliseconds;
        while (!stopping)
        {
            while (commands.TryTake(out var command))
            {
                try { command(); }
                catch (Exception ex) { WorkerError?.Invoke(ex.Message); }
            }

            if (stopping) break;
            long now = clock.ElapsedMilliseconds;
            if (running && now >= nextTick)
            {
                if (Native.cpusim_step(handle) == 0)
                {
                    running = false;
                    WorkerError?.Invoke("Simulation stopped.");
                }
                Publish();
                nextTick = now + 16;
                continue;
            }

            int wait = running ? (int)Math.Clamp(nextTick - now, 1, 16) : Timeout.Infinite;
            wake.WaitOne(wait);
        }
    }

    public void Dispose()
    {
        if (disposed) return;
        disposed = true;
        stopping = true;
        running = false;
        wake.Set();
        if (Thread.CurrentThread != thread) thread.Join();
        commands.Dispose();
        wake.Dispose();
    }
}
