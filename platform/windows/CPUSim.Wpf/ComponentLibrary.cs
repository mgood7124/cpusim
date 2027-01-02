using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;

namespace CPUSim;

internal sealed record ComponentDescriptor(int Type,string Name,string Category,string Description);

internal static class ComponentLibrary
{
    public static readonly IReadOnlyList<ComponentDescriptor> Components = new[]
    {
        new ComponentDescriptor(0,"Input","Sources","Toggle or pulse input"),
        new ComponentDescriptor(1,"Output","Sinks","Display a logic signal"),
        new ComponentDescriptor(2,"AND","Logic","High when both inputs are high"),
        new ComponentDescriptor(3,"OR","Logic","High when either input is high"),
        new ComponentDescriptor(4,"XOR","Logic","High when inputs differ"),
        new ComponentDescriptor(5,"NOT","Logic","Invert one input"),
        new ComponentDescriptor(6,"NAND","Logic","Inverted AND"),
        new ComponentDescriptor(7,"NOR","Logic","Inverted OR"),
        new ComponentDescriptor(8,"Clock","Sources","Periodic clock source")
    };

    public static void Populate(Panel host,Action<ComponentDescriptor> activate)
    {
        host.Children.Clear();
        foreach(var component in Components)
        {
            var button=new Button
            {
                Content=component.Name,Tag=component,ToolTip=component.Description,
                Margin=new Thickness(3),Padding=new Thickness(10,7,10,7),
                HorizontalContentAlignment=HorizontalAlignment.Stretch,
                Background=new SolidColorBrush(Color.FromRgb(42,53,67)),
                Foreground=Brushes.White,BorderBrush=new SolidColorBrush(Color.FromRgb(65,83,102))
            };
            button.Click+=(_,_)=>activate(component);
            host.Children.Add(button);
        }
    }
}
