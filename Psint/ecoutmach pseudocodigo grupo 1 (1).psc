// ============================================================
// ECO-UTMACH - TACHO INTELIGENTE
// PSeInt ejecuta una simulacion de las lecturas de los sensores.
// En el prototipo, los tiempos de eco se obtienen del ESP32.
// ============================================================

SubProceso RegistrarHistorial(historial Por Referencia, contHist Por Referencia, mensaje Por Valor)
	Si contHist < 100 Entonces
		contHist <- contHist + 1
		historial[contHist] <- mensaje
	FinSi
FinSubProceso


// Convierte la duracion del pulso ECHO del HC-SR04 a metros.
// La duracion se expresa en microsegundos.
Funcion distancia <- CalcularDistanciaMetros(duracionEco)
	Definir distancia Como Real
	distancia <- (duracionEco * 0.000343) / 2
FinFuncion


// Convierte la distancia medida por el sensor de nivel en porcentaje.
// distanciaVacio: distancia del sensor a la base cuando el tacho esta vacio.
// distanciaLleno: distancia del sensor a los residuos cuando esta lleno.
Funcion porcentaje <- CalcularPorcentajeLlenado(distanciaMedida, distanciaVacio, distanciaLleno)
	Definir porcentaje Como Real
	
	Si distanciaVacio <= distanciaLleno Entonces
		porcentaje <- 0
	SiNo
		porcentaje <- ((distanciaVacio - distanciaMedida) / (distanciaVacio - distanciaLleno)) * 100
		
		Si porcentaje < 0 Entonces
			porcentaje <- 0
		FinSi
		
		Si porcentaje > 100 Entonces
			porcentaje <- 100
		FinSi
	FinSi
FinFuncion


SubProceso AbrirTapa(c Por Valor, info Por Referencia, ubicaciones Por Referencia, historial Por Referencia, contHist Por Referencia)
	Si info[c,2] = 0 Entonces
		info[c,2] <- 1
		Escribir "Persona detectada a 0.5 m o menos."
		Escribir "La tapa se abre en ", ubicaciones[c]
		RegistrarHistorial(historial, contHist, Concatenar("Tapa abierta en ", ubicaciones[c]))
	FinSi
FinSubProceso


SubProceso CerrarTapa(c Por Valor, info Por Referencia, ubicaciones Por Referencia, historial Por Referencia, contHist Por Referencia)
	Si info[c,2] = 1 Entonces
		info[c,2] <- 0
		Escribir "La persona se alejo a mas de 0.5 m."
		Escribir "La tapa se cierra en ", ubicaciones[c]
		RegistrarHistorial(historial, contHist, Concatenar("Tapa cerrada en ", ubicaciones[c]))
	FinSi
FinSubProceso


SubProceso RevisarNivel(c Por Valor, porcentaje Por Valor, nivel Por Referencia, estado Por Referencia, info Por Referencia, ubicaciones Por Referencia, historial Por Referencia, contHist Por Referencia)
	Definir porcentajeEntero Como Entero
	
	// Se muestra el porcentaje como valor entero entre 0 y 100.
	porcentajeEntero <- Redon(porcentaje)
	Si porcentajeEntero < 0 Entonces
		porcentajeEntero <- 0
	FinSi
	Si porcentajeEntero > 100 Entonces
		porcentajeEntero <- 100
	FinSi
	
	nivel[c] <- porcentajeEntero
	info[c,1] <- porcentajeEntero
	
	Si porcentajeEntero >= 85 Entonces
		estado[c] <- "Lleno"
		Si info[c,3] = 0 Entonces
			info[c,3] <- 1
			Escribir "ALERTA: el tacho de ", ubicaciones[c], " esta lleno (", porcentajeEntero, "%)."
			Escribir "Se debe cambiar la funda o vaciar el tacho."
			RegistrarHistorial(historial, contHist, Concatenar("ALERTA: tacho lleno en ", ubicaciones[c]))
		FinSi
	SiNo
		Si porcentajeEntero >= 60 Entonces
			estado[c] <- "Casi lleno"
		SiNo
			estado[c] <- "Disponible"
		FinSi
		info[c,3] <- 0
	FinSi
FinSubProceso


SubProceso MostrarMenu
	Escribir ""
	Escribir "===== ECO-UTMACH: MONITOREO DE RESIDUOS ====="
	Escribir "1. Iniciar simulacion automatica de sensores"
	Escribir "2. Consultar estado de un contenedor"
	Escribir "3. Consultar historial y alertas"
	Escribir "4. Registrar vaciado o cambio de funda"
	Escribir "5. Mostrar resumen general"
	Escribir "6. Finalizar"
	Escribir "Seleccione una opcion:"
FinSubProceso


Algoritmo MonitoreoResiduosUTMACH
	Definir opcion, c, i, contHist, paso Como Entero
	Definir duracionFrontal, duracionNivel Como Real
	Definir distanciaPersona, distanciaPersonaMostrar, distanciaResiduos, porcentajeLlenado Como Real
	Definir distanciaVacio, distanciaLleno Como Real
	Definir nivel, info Como Entero
	Definir estado, ubicaciones, historial Como Caracter
	
	Dimension nivel[5]
	Dimension info[5,3]
	Dimension estado[5]
	Dimension ubicaciones[5]
	Dimension historial[100]
	
	// Calibracion de ejemplo para el tacho.
	// Ajustar estas distancias midiendo el tacho real:
	// distanciaVacio = sensor a la base con el tacho vacio.
	// distanciaLleno = sensor a la superficie cuando esta lleno.
	distanciaVacio <- 0.40
	distanciaLleno <- 0.05
	
	ubicaciones[1] <- "Biblioteca"
	ubicaciones[2] <- "Bloque A"
	ubicaciones[3] <- "Comedor"
	ubicaciones[4] <- "Parqueadero"
	ubicaciones[5] <- "Canchas deportivas"
	
	Para i <- 1 Hasta 5 Hacer
		nivel[i] <- 0
		estado[i] <- "Disponible"
		info[i,1] <- 0
		info[i,2] <- 0
		info[i,3] <- 0
	FinPara
	
	contHist <- 0
	
	Repetir
		MostrarMenu
		Leer opcion
		
		Segun opcion Hacer
			
			Caso 1:
				Escribir "Seleccione el contenedor a simular (1 a 5):"
				Leer c
				
				Si c >= 1 Y c <= 5 Entonces
					Escribir "Iniciando lecturas automaticas simuladas para ", ubicaciones[c]
					Escribir "No ingrese distancias: se calculan desde el tiempo de eco."
					
					// Cuatro lecturas de ejemplo del sensor frontal y de nivel.
					// En el hardware, reemplazar estos tiempos por los ECHO reales.
					Para paso <- 1 Hasta 4 Hacer
						Segun paso Hacer
							1:
								// Frontal: aprox. 0.80 m. Nivel: tacho al 20% aprox.
								duracionFrontal <- 4665
								duracionNivel <- 3265
							2:
								// Frontal: aprox. 0.40 m. Persona dentro del umbral.
								// Nivel: tacho al 50% aprox.
								duracionFrontal <- 2332
								duracionNivel <- 2041
							3:
								// Frontal: aprox. 0.30 m. Nivel cerca de lleno.
								duracionFrontal <- 1749
								duracionNivel <- 700
							4:
								// Persona alejada; residuos siguen cerca del limite de lleno.
								duracionFrontal <- 4665
								duracionNivel <- 700
						FinSegun
						
						distanciaPersona <- CalcularDistanciaMetros(duracionFrontal)
						distanciaResiduos <- CalcularDistanciaMetros(duracionNivel)
						porcentajeLlenado <- CalcularPorcentajeLlenado(distanciaResiduos, distanciaVacio, distanciaLleno)
						distanciaPersonaMostrar <- Redon(distanciaPersona * 100) / 100
						
						Escribir ""
						Escribir "Lectura ", paso
						Escribir "Distancia persona: ", distanciaPersonaMostrar, " m"
						Escribir "Distancia a residuos: ", Redon(distanciaResiduos * 100) / 100, " m"
						Escribir "Porcentaje de llenado: ", Redon(porcentajeLlenado), "%"
						
						Si distanciaPersona <= 0.5 Entonces
							AbrirTapa(c, info, ubicaciones, historial, contHist)
						SiNo
							CerrarTapa(c, info, ubicaciones, historial, contHist)
						FinSi
						
						RevisarNivel(c, porcentajeLlenado, nivel, estado, info, ubicaciones, historial, contHist)
					FinPara
					
					Escribir "Fin de la simulacion automatica."
				SiNo
					Escribir "Contenedor invalido."
				FinSi
				
			Caso 2:
				Escribir "Numero de contenedor (1 a 5):"
				Leer c
				Si c >= 1 Y c <= 5 Entonces
					Escribir "Ubicacion: ", ubicaciones[c]
					Escribir "Nivel: ", nivel[c], "%"
					Si info[c,2] = 1 Entonces
						Escribir "Tapa: Abierta"
					SiNo
						Escribir "Tapa: Cerrada"
					FinSi
					Escribir "Estado: ", estado[c]
					Si info[c,3] = 1 Entonces
						Escribir "Alerta pendiente: cambiar la funda o vaciar el tacho."
					SiNo
						Escribir "Sin alerta pendiente."
					FinSi
				SiNo
					Escribir "Contenedor invalido."
				FinSi
				
			Caso 3:
				Si contHist = 0 Entonces
					Escribir "Aun no hay registros."
				SiNo
					Escribir "===== HISTORIAL Y ALERTAS ====="
					Para i <- 1 Hasta contHist Hacer
						Escribir i, ". ", historial[i]
					FinPara
				FinSi
				
			Caso 4:
				Escribir "Numero de contenedor atendido (1 a 5):"
				Leer c
				Si c >= 1 Y c <= 5 Entonces
					Si info[c,3] = 1 Entonces
						nivel[c] <- 0
						info[c,1] <- 0
						info[c,3] <- 0
						estado[c] <- "Disponible"
						Escribir "Cambio de funda o vaciado registrado."
						RegistrarHistorial(historial, contHist, Concatenar("Tacho atendido en ", ubicaciones[c]))
					SiNo
						Escribir "Este tacho no tiene alerta pendiente."
					FinSi
				SiNo
					Escribir "Contenedor invalido."
				FinSi
				
			Caso 5:
				Escribir "===== RESUMEN GENERAL ====="
				Para i <- 1 Hasta 5 Hacer
					Escribir ubicaciones[i], ": ", nivel[i], "% - ", estado[i]
				FinPara
				
			Caso 6:
				Escribir "Programa finalizado."
				
			De Otro Modo:
				Escribir "Opcion no valida."
		FinSegun
		
	Hasta Que opcion = 6
FinAlgoritmo