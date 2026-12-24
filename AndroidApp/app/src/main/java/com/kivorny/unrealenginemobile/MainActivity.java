package com.kivorny.unrealenginemobile;

import android.app.Activity;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.View;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/**
 * Casca fina do Unreal Engine Mobile.
 *
 * Igual a Sharp Engine, a interface inteira e desenhada em C++
 * (app/src/main/cpp/main.cpp), adaptando para mobile a interface que ja
 * existe no editor desktop da Epic: Project Browser, tela de loading e
 * editor simples (viewport, Outliner, Details). A logo oficial exata e
 * preenchida no C++ via stencil even-odd, por isso a superficie pede
 * stencil de 8 bits. Este Java so cria a superficie OpenGL ES 2.0 em
 * tela cheia landscape e repassa toque e botao voltar para o nativo.
 */
public class MainActivity extends Activity {

    static {
        System.loadLibrary("UnrealEngineMobile");
    }

    private native void nativeInit();
    private native void nativeResize(int width, int height);
    private native void nativeDraw();
    private native void nativeTouch(int action, float x, float y);
    private native boolean nativeBack();
    private native String nativeVersion();

    private GLSurfaceView glView;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);

        glView = new GLSurfaceView(this);
        glView.setEGLContextClientVersion(2);
        // RGBA 8/8/8/8, depth 16, stencil 8 (logo oficial via stencil)
        glView.setEGLConfigChooser(8, 8, 8, 8, 16, 8);
        glView.setRenderer(new GLSurfaceView.Renderer() {
            @Override
            public void onSurfaceCreated(GL10 gl, EGLConfig config) {
                nativeInit();
            }

            @Override
            public void onSurfaceChanged(GL10 gl, int width, int height) {
                nativeResize(width, height);
            }

            @Override
            public void onDrawFrame(GL10 gl) {
                nativeDraw();
            }
        });
        glView.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        glView.setOnTouchListener((view, event) -> {
            int action;
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    action = 0;
                    break;
                case MotionEvent.ACTION_UP:
                    action = 1;
                    break;
                case MotionEvent.ACTION_MOVE:
                    action = 2;
                    break;
                case MotionEvent.ACTION_CANCEL:
                default:
                    action = 3;
                    break;
            }
            nativeTouch(action, event.getX(), event.getY());
            return true;
        });

        setContentView(glView);
    }

    @Override
    protected void onResume() {
        super.onResume();
        glView.onResume();
        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
    }

    @Override
    protected void onPause() {
        glView.onPause();
        super.onPause();
    }

    @Override
    public void onBackPressed() {
        if (!nativeBack()) {
            super.onBackPressed();
        }
    }
}
