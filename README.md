# Precise Tap

Mod de Geode que aplica cada clic en el sub-frame donde ocurrió, pensado para
celular y 60 Hz.

## Cómo funciona

1. Cada clic se guarda con su hora (`steady_clock`) en lugar de aplicarse al inicio del frame.
2. Al procesar el frame, la física se divide: avanza hasta el instante del clic, aplica el clic y sigue.
3. En celular los toques llegan agrupados al hilo de render, así que la hora capturada es tardía.
   El ajuste **Compensación móvil** corre la hora hacia atrás una fracción del frame
   (0.5 por defecto, unos 8 ms a 60 Hz) para centrar el error.

## Compilar

Necesitas el Geode SDK y la CLI de Geode (`geode sdk install`).

    export GEODE_SDK=/ruta/al/geode/sdk
    geode build

Para Android sin armar toolchain local, usa la acción de GitHub
`geode-sdk/build-geode-mod`: sube este proyecto a un repositorio y descarga el
`.geode` generado.

## Estado

Primera versión **sin compilar ni probar**. Puede requerir ajustes:

- Las firmas de `handleButton` y `processCommands` deben coincidir con los
  bindings de tu versión de GD/Geode. Revisa los headers de `GJBaseGameLayer`.
- En 2.2 los botones también pasan por una cola interna (`processQueuedButtons`).
  Si notas clics duplicados o perdidos, hay que enganchar ahí en lugar de en `handleButton`.
- La hora exacta del toque en Android solo se obtiene en el hilo de UI (Java).
  Sin eso, la compensación es una heurística, no una medición.
- Probar con un nivel fácil y comparar contra CBF original antes de usarlo en serio.
