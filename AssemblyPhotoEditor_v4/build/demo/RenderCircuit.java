import java.awt.*;
import java.awt.image.BufferedImage;
import java.io.File;
import java.lang.reflect.*;
import javax.imageio.ImageIO;

public class RenderCircuit {
    static Class<?> type(String name) throws Exception {
        return Class.forName("com.cburch.logisim." + name);
    }
    public static void main(String[] args) throws Exception {
        System.setProperty("java.awt.headless", "true");
        Object loader = type("file.Loader").getConstructor(Component.class).newInstance((Component)null);
        Object file = loader.getClass().getMethod("openLogisimFile", File.class).invoke(loader, new File(args[0]));
        Object circuit = file.getClass().getMethod("getCircuit", String.class).invoke(file, "PixelCore");
        Object project=type("proj.Project").getConstructor(type("file.LogisimFile")).newInstance(file);
        Object state=type("circuit.CircuitState").getMethod("createRootState",type("proj.Project"),type("circuit.Circuit"),Thread.class).invoke(null,project,circuit,Thread.currentThread());
        for(Object comp:(java.util.Set<?>)circuit.getClass().getMethod("getNonWires").invoke(circuit)) {
            Object location=comp.getClass().getMethod("getLocation").invoke(comp);
            int cx=(Integer)location.getClass().getMethod("getX").invoke(location);
            int cy=(Integer)location.getClass().getMethod("getY").invoke(location);
            if(cx==100 && (cy==100||cy==200||cy==300)) {
                Object pinState=state.getClass().getMethod("getInstanceState",type("comp.Component")).invoke(state,comp);
                int value=new int[]{90,150,60}[cy/100-1];
                Object bits=type("data.Value").getMethod("createKnown",int.class,long.class).invoke(null,8,(long)value);
                Object pin=type("std.wiring.Pin").getField("FACTORY").get(null);
                pin.getClass().getMethod("driveInputPin",type("instance.InstanceState"),type("data.Value")).invoke(pin,pinState,bits);
            }
        }
        Object propagator=state.getClass().getMethod("getPropagator").invoke(state);
        propagator.getClass().getMethod("propagate").invoke(propagator);
        BufferedImage measure = new BufferedImage(10,10,BufferedImage.TYPE_INT_RGB);
        Graphics2D mg=measure.createGraphics();
        Object bounds = circuit.getClass().getMethod("getBounds",Graphics.class).invoke(circuit,mg);
        mg.dispose();
        int x=(Integer)bounds.getClass().getMethod("getX").invoke(bounds);
        int y=(Integer)bounds.getClass().getMethod("getY").invoke(bounds);
        int w=(Integer)bounds.getClass().getMethod("getWidth").invoke(bounds);
        int h=(Integer)bounds.getClass().getMethod("getHeight").invoke(bounds);
        int scale=2,margin=24;
        BufferedImage image=new BufferedImage((w+margin*2)*scale,(h+margin*2)*scale,BufferedImage.TYPE_INT_RGB);
        Graphics2D g=image.createGraphics();
        Object bg=type("prefs.AppPreferences").getField("CANVAS_BG_COLOR").get(null);
        int bgValue=(Integer)type("prefs.PrefMonitor").getMethod("get").invoke(bg);
        g.setColor(new Color(bgValue));
        g.fillRect(0,0,image.getWidth(),image.getHeight());
        g.scale(scale,scale);
        g.translate(margin-x,margin-y);
        g.setColor(Color.BLACK);
        Object context=type("comp.ComponentDrawContext").getConstructor(Component.class,type("circuit.Circuit"),type("circuit.CircuitState"),Graphics.class,Graphics.class).newInstance(null,circuit,state,g,g);
        context.getClass().getMethod("setShowState",boolean.class).invoke(context,true);
        circuit.getClass().getMethod("draw",type("comp.ComponentDrawContext"),java.util.Collection.class).invoke(circuit,context,null);
        g.dispose();
        ImageIO.write(image,"PNG",new File(args[1]));
        System.out.println("Rendered actual Logisim circuit "+w+" x "+h+" logical pixels");
        System.exit(0);
    }
}





