package com.kivorny.unrealenginemobile;

import android.app.Activity;
import android.graphics.Color;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

/**
 * Tela inicial do Unreal Engine Mobile.
 *
 * Esta e a base Gradle/Android do app: tela landscape em tela cheia e a
 * biblioteca nativa (C++) carregada via JNI. A integracao dos modulos do
 * motor (Engine/Source) entra sobre esta base nas proximas etapas.
 */
public class MainActivity extends Activity {

    private static boolean nativeLoaded = false;

    static {
        try {
            System.loadLibrary("UnrealEngineMobile");
            nativeLoaded = true;
        } catch (UnsatisfiedLinkError e) {
            nativeLoaded = false;
        }
    }

    private native String nativeVersion();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setGravity(Gravity.CENTER);
        root.setBackgroundColor(Color.parseColor("#05070A"));
        int pad = dp(32);
        root.setPadding(pad, pad, pad, pad);

        TextView title = new TextView(this);
        title.setText("UNREAL ENGINE");
        title.setTextColor(Color.parseColor("#EBF0F8"));
        title.setTextSize(34);
        title.setGravity(Gravity.CENTER);
        root.addView(title);

        TextView subtitle = new TextView(this);
        subtitle.setText("MOBILE");
        subtitle.setTextColor(Color.parseColor("#2563EB"));
        subtitle.setTextSize(34);
        subtitle.setGravity(Gravity.CENTER);
        root.addView(subtitle);

        TextView status = new TextView(this);
        status.setText(nativeLoaded
                ? "Base Android pronta - nativo: " + nativeVersion()
                : "Base Android pronta - biblioteca nativa nao carregada");
        status.setTextColor(Color.parseColor("#808CA2"));
        status.setTextSize(15);
        status.setGravity(Gravity.CENTER);
        LinearLayout.LayoutParams statusParams = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        statusParams.topMargin = dp(16);
        statusParams.bottomMargin = dp(28);
        root.addView(status, statusParams);

        root.addView(makeButton("Novo Projeto", v ->
                Toast.makeText(this, "Editor em integracao", Toast.LENGTH_SHORT).show()));
        root.addView(makeButton("Abrir Projeto", v ->
                Toast.makeText(this, "Editor em integracao", Toast.LENGTH_SHORT).show()));

        setContentView(root);
    }

    private Button makeButton(String text, View.OnClickListener listener) {
        Button button = new Button(this);
        button.setText(text);
        button.setTextColor(Color.parseColor("#EBF0F8"));
        button.setBackgroundColor(Color.parseColor("#11161F"));
        button.setOnClickListener(listener);
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(dp(280), dp(56));
        params.topMargin = dp(10);
        button.setLayoutParams(params);
        return button;
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }
}
