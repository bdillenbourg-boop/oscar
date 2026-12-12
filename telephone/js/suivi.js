// OSCAR · repérage des visages avec la caméra frontale du S23 Ultra.
// Détection faite sur le téléphone (MediaPipe), aucune image ne sort de l'appareil.

const MP = "https://cdn.jsdelivr.net/npm/@mediapipe/tasks-vision@1.4.0";
const MODELE = "https://storage.googleapis.com/mediapipe-models/face_detector/blaze_face_short_range/float16/1/blaze_face_short_range.tflite";

export class Suivi {
  constructor(video) {
    this.video = video;
    this.detecteur = null;
    this.actif = false;
    this.onVisage = () => {};   // ({present, x, y, taille}) environ 15 fois par seconde
    this.dernierTemps = -1;
  }

  async demarrer() {
    const { FaceDetector, FilesetResolver } = await import(`${MP}/vision_bundle.mjs`);
    const vision = await FilesetResolver.forVisionTasks(`${MP}/wasm`);
    const options = (delegate) => ({
      baseOptions: { modelAssetPath: MODELE, delegate },
      runningMode: "VIDEO",
      minDetectionConfidence: 0.5,
    });
    try { this.detecteur = await FaceDetector.createFromOptions(vision, options("GPU")); }
    catch { this.detecteur = await FaceDetector.createFromOptions(vision, options("CPU")); }

    const flux = await navigator.mediaDevices.getUserMedia({
      video: { facingMode: "user", width: { ideal: 640 }, height: { ideal: 480 } },
      audio: false,
    });
    this.video.srcObject = flux;
    await this.video.play();
    this.actif = true;
    this.boucle();
  }

  arreter() {
    this.actif = false;
    this.video.srcObject?.getTracks().forEach((p) => p.stop());
  }

  boucle() {
    if (!this.actif) return;
    setTimeout(() => this.boucle(), 66);  // ≈ 15 images par seconde : suffisant et économe
    const v = this.video;
    if (v.readyState < 2 || v.currentTime === this.dernierTemps) return;
    this.dernierTemps = v.currentTime;
    const res = this.detecteur.detectForVideo(v, performance.now());
    if (!res.detections.length) { this.onVisage({ present: false }); return; }

    // On suit le plus grand visage, c'est-à-dire la personne la plus proche
    const b = res.detections
      .map((d) => d.boundingBox)
      .sort((a, c) => c.width * c.height - a.width * a.height)[0];
    const W = v.videoWidth, H = v.videoHeight;
    this.onVisage({
      present: true,
      // Position dans l'image, de −1 (gauche, haut) à 1 (droite, bas)
      x: ((b.originX + b.width / 2) / W) * 2 - 1,
      y: ((b.originY + b.height * 0.42) / H) * 2 - 1,   // on vise les yeux, pas le centre du visage
      taille: b.width / W,
    });
  }
}
